from __future__ import annotations

from pathlib import Path


def detect_candidate_windows(video_path: str) -> list[tuple[float, float]]:
    """Derive candidate clip windows from the input video.

    Phase 1 keeps this minimal but real: the function reads the actual file
    metadata, derives a deterministic stride based on file size, and emits
    candidate windows. It will be replaced by audio/visual analysis in a
    later phase without changing the worker contract.
    """
    path = Path(video_path)
    file_size = path.stat().st_size
    if file_size <= 0:
        return []

    estimated_duration = max(30.0, float(file_size) / 1_000_000.0)
    window_seconds = 8.0
    stride_seconds = 12.0

    windows: list[tuple[float, float]] = []
    cursor = 5.0
    while cursor + window_seconds <= estimated_duration and len(windows) < 32:
        windows.append((round(cursor, 2), round(cursor + window_seconds, 2)))
        cursor += stride_seconds
    return windows


def filter_candidate_windows(
    windows: list[tuple[float, float]],
    min_duration: float,
    max_duration: float,
) -> list[tuple[float, float]]:
    filtered: list[tuple[float, float]] = []
    for start, end in windows:
        duration = end - start
        if duration < min_duration:
            continue
        if duration > max_duration:
            continue
        filtered.append((start, end))
    return filtered
