from __future__ import annotations

from pathlib import Path
from typing import Iterator

from .activity import adaptive_thresholds, compute_activity_samples, iter_activity_samples
from .roi import build_soft_roi
from .state_machine import StreamingActivitySegmenter, segment_activity


def detect_candidate_windows(
    video_path: str,
    min_duration: float = 3.0,
    max_duration: float = float("inf"),
    progress_callback=None,
) -> list[tuple[float, float]]:
    """Derive candidate clip windows from visual activity in the input video."""
    path = Path(video_path)
    if not path.exists() or path.stat().st_size <= 0:
        return []

    roi_mask = build_soft_roi(str(path), progress_callback=progress_callback)
    activity_samples = compute_activity_samples(str(path), roi_mask, progress_callback=progress_callback)
    if not activity_samples:
        return []

    if progress_callback:
        progress_callback("segment", "Segmenting rally candidates", 95, 100, 95.0)
    scores = [score for _time, score in activity_samples]
    enter_threshold, exit_threshold = adaptive_thresholds(scores)
    return segment_activity(
        activity_samples,
        enter_threshold=enter_threshold,
        exit_threshold=exit_threshold,
        min_duration=min_duration,
        max_duration=max_duration,
    )


def iter_candidate_windows(
    video_path: str,
    min_duration: float = 3.0,
    max_duration: float = float("inf"),
    progress_callback=None,
    calibration_sample_count: int = 30,
    roi_sample_count: int = 45,
) -> Iterator[tuple[float, float]]:
    """Yield candidate clip windows while visual activity is still being scanned."""
    path = Path(video_path)
    if not path.exists() or path.stat().st_size <= 0:
        return

    roi_mask = build_soft_roi(str(path), max_samples=roi_sample_count, progress_callback=progress_callback)
    sample_iter = iter_activity_samples(str(path), roi_mask, progress_callback=progress_callback)
    calibration_samples: list[tuple[float, float]] = []

    for sample in sample_iter:
        calibration_samples.append(sample)
        if len(calibration_samples) >= calibration_sample_count:
            break

    if not calibration_samples:
        return

    if progress_callback:
        progress_callback("segment", "Segmenting rally candidates", 30, 100, 30.0)
    scores = [score for _time, score in calibration_samples]
    enter_threshold, exit_threshold = adaptive_thresholds(scores)
    segmenter = StreamingActivitySegmenter(
        enter_threshold=enter_threshold,
        exit_threshold=exit_threshold,
        min_duration=min_duration,
        max_duration=max_duration,
        merge_gap=0.0,
    )

    for time, score in calibration_samples:
        yield from segmenter.push(time, score)
    for time, score in sample_iter:
        yield from segmenter.push(time, score)
    yield from segmenter.finish()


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
