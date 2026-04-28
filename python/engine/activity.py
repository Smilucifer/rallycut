from __future__ import annotations

from statistics import median

import cv2
import numpy as np


def adaptive_thresholds(
    scores: list[float],
    enter_k: float = 2.5,
    exit_k: float = 1.2,
) -> tuple[float, float]:
    if not scores:
        return (0.0, 0.0)

    baseline = median(scores)
    deviations = [abs(score - baseline) for score in scores]
    mad = median(deviations)
    if mad == 0:
        positive = [score for score in scores if score > baseline]
        mad = median([score - baseline for score in positive]) if positive else max(baseline, 1e-6)

    enter = baseline + enter_k * mad
    exit = baseline + exit_k * mad
    return (float(enter), float(exit))


def median_smooth(scores: list[float], window_size: int = 5) -> list[float]:
    if not scores:
        return []
    if window_size <= 1:
        return list(scores)

    radius = window_size // 2
    smoothed: list[float] = []
    for index in range(len(scores)):
        start = max(0, index - radius)
        end = min(len(scores), index + radius + 1)
        smoothed.append(float(median(scores[start:end])))
    return smoothed


def compute_activity_samples(
    video_path: str,
    roi_mask: np.ndarray,
    sample_interval: float = 0.2,
    long_interval: float = 1.0,
    max_width: int = 480,
    progress_callback=None,
) -> list[tuple[float, float]]:
    capture = cv2.VideoCapture(video_path)
    if not capture.isOpened():
        return []

    fps = capture.get(cv2.CAP_PROP_FPS) or 30.0
    frame_count = int(capture.get(cv2.CAP_PROP_FRAME_COUNT) or 0)
    frame_step = max(1, int(round(fps * sample_interval)))
    long_steps = max(1, int(round(long_interval / sample_interval)))
    total_samples = max(1, frame_count // frame_step) if frame_count > 0 else None
    sampled_frames: list[np.ndarray] = []
    times: list[float] = []
    scores: list[float] = []
    frame_index = 0

    if progress_callback:
        progress_callback("scan", "Scanning visual activity", 0, total_samples, 25.0)

    while True:
        ok = capture.grab()
        if not ok:
            break
        if frame_index % frame_step != 0:
            frame_index += 1
            continue

        ok, frame = capture.retrieve()
        if not ok:
            break
        frame = _resize_frame(frame, max_width)
        gray = cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY).astype(np.float32)
        mask = _resize_mask(roi_mask, gray.shape)
        time = frame_index / fps

        if sampled_frames:
            short_score = _weighted_frame_diff(gray, sampled_frames[-1], mask)
            long_reference = sampled_frames[max(0, len(sampled_frames) - long_steps)]
            long_score = _weighted_frame_diff(gray, long_reference, mask)
            scores.append(0.7 * short_score + 0.3 * long_score)
            times.append(time)

        sampled_frames.append(gray)
        if progress_callback and total_samples and len(sampled_frames) % 100 == 0:
            percent = 25.0 + min(65.0, (len(sampled_frames) / total_samples) * 65.0)
            progress_callback("scan", "Scanning visual activity", len(sampled_frames), total_samples, percent)
        frame_index += 1

    capture.release()
    if progress_callback:
        progress_callback("scan", "Scanning visual activity", len(sampled_frames), total_samples, 90.0)

    smoothed = median_smooth(scores, window_size=5)
    return [(round(time, 2), score) for time, score in zip(times, smoothed, strict=False)]


def _resize_mask(mask: np.ndarray, shape: tuple[int, int]) -> np.ndarray:
    height, width = shape
    if mask.shape == shape:
        resized = mask
    else:
        resized = cv2.resize(mask.astype(np.float32), (width, height), interpolation=cv2.INTER_LINEAR)
    return np.maximum(resized.astype(np.float32), 1e-6)


def _resize_frame(frame: np.ndarray, max_width: int) -> np.ndarray:
    if max_width <= 0 or frame.shape[1] <= max_width:
        return frame
    scale = max_width / frame.shape[1]
    height = max(1, int(round(frame.shape[0] * scale)))
    return cv2.resize(frame, (max_width, height), interpolation=cv2.INTER_AREA)


def _weighted_frame_diff(current: np.ndarray, previous: np.ndarray, mask: np.ndarray) -> float:
    diff = np.abs(current - previous)
    return float((diff * mask).sum() / mask.sum() / 255.0)
