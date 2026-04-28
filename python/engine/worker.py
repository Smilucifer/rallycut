from __future__ import annotations

import argparse
import json
import queue
import sys
import threading
from pathlib import Path
from typing import Iterator

from .analyzer import detect_candidate_windows, iter_candidate_windows
from .protocol import (
    analysis_completed_event,
    analysis_failed_event,
    clip_discovered_event,
    clip_refined_event,
    progress_event,
)
from .refine import refine_window

MIN_CLIP_DURATION = 1.0
MAX_CLIP_DURATION = 30.0


def run_analysis_session(session_id: str, video_path: str) -> Iterator[dict]:
    path = Path(video_path)
    if not path.exists():
        yield analysis_failed_event(session_id, f"Video file not found: {video_path}")
        return

    try:
        yield progress_event(session_id, "scan", "Preparing visual analysis", 0, 100, 0.0)
        clip_count = 0
        for kind, payload in _stream_windows_with_progress(session_id, video_path):
            if kind == "progress":
                yield payload
                continue

            start_time, end_time = payload  # type: ignore[misc]
            if not _is_supported_clip_duration(start_time, end_time):
                continue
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
        yield progress_event(session_id, "complete", "No candidate clips found", 0, 0, 100.0)
        yield analysis_completed_event(session_id, 0)
        return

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
