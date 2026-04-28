from __future__ import annotations

import cv2
import numpy as np


def build_soft_roi(
    video_path: str,
    sample_interval: float = 1.0,
    max_samples: int = 180,
    block_size: int = 16,
) -> np.ndarray:
    capture = cv2.VideoCapture(video_path)
    if not capture.isOpened():
        return np.ones((1, 1), dtype=np.float32)

    fps = capture.get(cv2.CAP_PROP_FPS) or 30.0
    frame_step = max(1, int(round(fps * sample_interval)))
    previous: np.ndarray | None = None
    heatmap: np.ndarray | None = None
    sample_count = 0
    frame_index = 0

    while sample_count < max_samples:
        ok, frame = capture.read()
        if not ok:
            break
        if frame_index % frame_step != 0:
            frame_index += 1
            continue

        gray = cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY)
        if previous is not None:
            diff = cv2.absdiff(gray, previous).astype(np.float32)
            block_map = _block_average(diff, block_size)
            heatmap = block_map if heatmap is None else heatmap + block_map
        previous = gray
        sample_count += 1
        frame_index += 1

    capture.release()

    if heatmap is None:
        return np.ones((1, 1), dtype=np.float32)
    return _soft_mask_from_heatmap(heatmap)


def _block_average(frame: np.ndarray, block_size: int) -> np.ndarray:
    height, width = frame.shape
    block_h = max(1, height // block_size)
    block_w = max(1, width // block_size)
    resized = cv2.resize(frame, (block_w, block_h), interpolation=cv2.INTER_AREA)
    return resized.astype(np.float32)


def _soft_mask_from_heatmap(heatmap: np.ndarray) -> np.ndarray:
    blurred = cv2.GaussianBlur(heatmap, (0, 0), sigmaX=2.0)
    median = float(np.median(blurred))
    mad = float(np.median(np.abs(blurred - median))) or 1e-6
    threshold = median + 1.5 * mad
    binary = (blurred > threshold).astype(np.uint8)

    component_count, labels, stats, _centroids = cv2.connectedComponentsWithStats(binary)
    if component_count <= 1:
        return np.ones_like(blurred, dtype=np.float32)

    best_label = max(
        range(1, component_count),
        key=lambda label: stats[label, cv2.CC_STAT_AREA] * float(blurred[labels == label].sum()),
    )
    mask = (labels == best_label).astype(np.float32)
    mask = cv2.GaussianBlur(mask, (0, 0), sigmaX=2.0)
    if float(mask.max()) == 0.0:
        return np.ones_like(blurred, dtype=np.float32)
    mask = mask / float(mask.max())
    return np.maximum(mask, 0.2).astype(np.float32)
