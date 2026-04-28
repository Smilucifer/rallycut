from __future__ import annotations

from enum import Enum


class _State(Enum):
    IDLE = "idle"
    MAYBE_RALLY = "maybe_rally"
    RALLY = "rally"
    MAYBE_ENDED = "maybe_ended"


def segment_activity(
    samples: list[tuple[float, float]],
    enter_threshold: float,
    exit_threshold: float,
    confirm_frames: int = 4,
    exit_frames: int = 8,
    min_duration: float = 1.0,
    max_duration: float = 60.0,
    merge_gap: float = 1.0,
) -> list[tuple[float, float]]:
    windows: list[tuple[float, float]] = []
    state = _State.IDLE
    maybe_start = 0.0
    high_count = 0
    low_count = 0

    for time, score in samples:
        if state == _State.IDLE:
            if score > enter_threshold:
                state = _State.MAYBE_RALLY
                maybe_start = time
                high_count = 1
            continue

        if state == _State.MAYBE_RALLY:
            if score > enter_threshold:
                high_count += 1
                if high_count >= confirm_frames:
                    state = _State.RALLY
                    low_count = 0
            else:
                state = _State.IDLE
                high_count = 0
            continue

        if state == _State.RALLY:
            if score < exit_threshold:
                state = _State.MAYBE_ENDED
                low_count = 1
            continue

        if state == _State.MAYBE_ENDED:
            if score > enter_threshold:
                state = _State.RALLY
                low_count = 0
            elif score < exit_threshold:
                low_count += 1
                if low_count >= exit_frames:
                    windows.append((maybe_start, time))
                    state = _State.IDLE
                    high_count = 0
                    low_count = 0
            else:
                low_count = 0

    return _filter_and_merge_windows(windows, min_duration, max_duration, merge_gap)


def _filter_and_merge_windows(
    windows: list[tuple[float, float]],
    min_duration: float,
    max_duration: float,
    merge_gap: float,
) -> list[tuple[float, float]]:
    filtered = [
        (start, end)
        for start, end in windows
        if min_duration <= end - start <= max_duration
    ]
    if not filtered:
        return []

    merged: list[tuple[float, float]] = [filtered[0]]
    for start, end in filtered[1:]:
        prev_start, prev_end = merged[-1]
        if start - prev_end < merge_gap:
            merged[-1] = (prev_start, end)
        else:
            merged.append((start, end))
    return [(round(start, 2), round(end, 2)) for start, end in merged]
