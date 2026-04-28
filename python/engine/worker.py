from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path
from typing import Iterator

from .analyzer import detect_candidate_windows, filter_candidate_windows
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
        yield progress_event(session_id, "scan", "Scanning video for candidate windows", 1, 3, 33.0)
        windows = detect_candidate_windows(video_path)
    except Exception as exc:  # noqa: BLE001
        yield analysis_failed_event(session_id, f"Scan failed: {exc}")
        return

    filtered = filter_candidate_windows(
        windows,
        min_duration=MIN_CLIP_DURATION,
        max_duration=MAX_CLIP_DURATION,
    )
    total = len(filtered)

    if total == 0:
        yield progress_event(session_id, "complete", "No candidate clips found", total, total, 100.0)
        yield analysis_completed_event(session_id, 0)
        return

    for index, (start_time, end_time) in enumerate(filtered):
        clip_id = f"clip-{index + 1}"
        yield clip_discovered_event(session_id, clip_id, index, start_time, end_time)
        refined_start, refined_end = refine_window(start_time, end_time)
        yield clip_refined_event(session_id, clip_id, refined_start, refined_end)
        percent = round(((index + 1) / total) * 100.0, 1)
        yield progress_event(
            session_id,
            "refine",
            f"Refining clip {index + 1} of {total}",
            index + 1,
            total,
            percent,
        )

    yield analysis_completed_event(session_id, total)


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
