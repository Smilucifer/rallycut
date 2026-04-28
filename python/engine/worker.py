from __future__ import annotations

import argparse
import json
import queue
import sys
import threading
import time
from pathlib import Path
from typing import Iterator

from .analyzer import detect_candidate_windows, iter_candidate_windows
from .protocol import (
    analysis_benchmark_event,
    analysis_completed_event,
    analysis_failed_event,
    clip_discovered_event,
    clip_refined_event,
    progress_event,
)
from .refine import refine_window

MIN_CLIP_DURATION = 1.0
MAX_CLIP_DURATION = float("inf")


def run_analysis_session(session_id: str, video_path: str) -> Iterator[dict]:
    path = Path(video_path)
    if not path.exists():
        yield analysis_failed_event(session_id, f"Video file not found: {video_path}")
        return

    benchmark = _AnalysisBenchmark(time.perf_counter())
    try:
        yield progress_event(session_id, "scan", "Preparing visual analysis", 0, 100, 0.0)
        clip_count = 0
        for kind, payload in _stream_windows_with_progress(session_id, video_path):
            if kind == "progress":
                benchmark.record_progress(payload["payload"], time.perf_counter())  # type: ignore[index]
                yield payload
                continue

            start_time, end_time = payload  # type: ignore[misc]
            if not _is_supported_clip_duration(start_time, end_time):
                continue
            benchmark.record_clip(time.perf_counter())
            clip_id = f"clip-{clip_count + 1}"
            yield clip_discovered_event(session_id, clip_id, clip_count, start_time, end_time)
            refined_start, refined_end = refine_window(start_time, end_time)
            yield clip_refined_event(session_id, clip_id, refined_start, refined_end)
            clip_count += 1
            yield progress_event(
                session_id,
                "refine",
                f"Refined clip {clip_count}",
                clip_count,
                None,
                None,
            )
    except Exception as exc:  # noqa: BLE001
        yield analysis_failed_event(session_id, f"Scan failed: {exc}")
        return

    if clip_count == 0:
        yield benchmark.event(session_id, clip_count, time.perf_counter())
        yield progress_event(session_id, "complete", "No candidate clips found", 0, 0, 100.0)
        yield analysis_completed_event(session_id, 0)
        return

    yield benchmark.event(session_id, clip_count, time.perf_counter())
    yield analysis_completed_event(session_id, clip_count)


def _detect_windows_with_progress(session_id: str, video_path: str) -> Iterator[dict]:
    events: queue.Queue[tuple[str, object]] = queue.Queue()

    def progress_callback(
        stage: str,
        message: str,
        current: int | None,
        total: int | None,
        percent: float | None,
    ) -> None:
        events.put(("progress", progress_event(session_id, stage, message, current, total, percent)))

    def run_detection() -> None:
        try:
            windows = detect_candidate_windows(video_path, progress_callback=progress_callback)
            events.put(("done", windows))
        except Exception as exc:  # noqa: BLE001
            events.put(("error", exc))

    thread = threading.Thread(target=run_detection, daemon=True)
    thread.start()

    while True:
        kind, payload = events.get()
        if kind == "progress":
            yield payload
            continue
        thread.join()
        if kind == "error":
            raise payload  # type: ignore[misc]
        return payload  # type: ignore[misc]


def _stream_windows_with_progress(session_id: str, video_path: str) -> Iterator[tuple[str, object]]:
    events: queue.Queue[tuple[str, object]] = queue.Queue()

    def progress_callback(
        stage: str,
        message: str,
        current: int | None,
        total: int | None,
        percent: float | None,
    ) -> None:
        events.put(("progress", progress_event(session_id, stage, message, current, total, percent)))

    def run_detection() -> None:
        try:
            for window in iter_candidate_windows(video_path, progress_callback=progress_callback):
                events.put(("window", window))
            events.put(("done", None))
        except Exception as exc:  # noqa: BLE001
            events.put(("error", exc))

    thread = threading.Thread(target=run_detection, daemon=True)
    thread.start()

    while True:
        kind, payload = events.get()
        if kind in {"progress", "window"}:
            yield (kind, payload)
            continue
        thread.join()
        if kind == "error":
            raise payload  # type: ignore[misc]
        return


def _is_supported_clip_duration(start_time: float, end_time: float) -> bool:
    duration = end_time - start_time
    return MIN_CLIP_DURATION <= duration <= MAX_CLIP_DURATION


class _AnalysisBenchmark:
    def __init__(self, started_at: float) -> None:
        self._started_at = started_at
        self._first_clip_at: float | None = None
        self._stages: dict[str, dict[str, float | int]] = {}
        self._stage_order: list[str] = []

    def record_progress(self, payload: dict, observed_at: float) -> None:
        stage = str(payload.get("stage") or "unknown")
        if stage not in self._stages:
            self._stage_order.append(stage)
            self._stages[stage] = {
                "first_at": observed_at,
                "last_at": observed_at,
                "events": 0,
            }
        stats = self._stages[stage]
        stats["last_at"] = observed_at
        stats["events"] = int(stats["events"]) + 1

    def record_clip(self, observed_at: float) -> None:
        if self._first_clip_at is None:
            self._first_clip_at = observed_at

    def event(self, session_id: str, clip_count: int, finished_at: float) -> dict:
        return analysis_benchmark_event(
            session_id,
            elapsed_ms=_elapsed_ms(self._started_at, finished_at),
            first_clip_elapsed_ms=(
                _elapsed_ms(self._started_at, self._first_clip_at)
                if self._first_clip_at is not None
                else None
            ),
            clip_count=clip_count,
            stages=[
                {
                    "stage": stage,
                    "first_elapsed_ms": _elapsed_ms(self._started_at, float(self._stages[stage]["first_at"])),
                    "last_elapsed_ms": _elapsed_ms(self._started_at, float(self._stages[stage]["last_at"])),
                    "duration_ms": _elapsed_ms(
                        float(self._stages[stage]["first_at"]),
                        float(self._stages[stage]["last_at"]),
                    ),
                    "events": int(self._stages[stage]["events"]),
                }
                for stage in self._stage_order
            ],
        )


def _elapsed_ms(started_at: float, finished_at: float | None) -> int | None:
    if finished_at is None:
        return None
    return max(0, int(round((finished_at - started_at) * 1000)))


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Badminton highlight analysis worker")
    parser.add_argument("--session-id", required=True)
    parser.add_argument("--video-path", required=True)
    args = parser.parse_args(argv)

    for event in run_analysis_session(args.session_id, args.video_path):
        sys.stdout.write(json.dumps(event, ensure_ascii=False))
        sys.stdout.write("\n")
        sys.stdout.flush()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
