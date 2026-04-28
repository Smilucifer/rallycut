from __future__ import annotations


def refine_window(start_time: float, end_time: float) -> tuple[float, float]:
    return (max(0.0, start_time - 0.25), end_time + 0.25)


def refine_window_from_activity(
    start_time: float,
    end_time: float,
    activity_samples: list[tuple[float, float]],
    search_radius: float = 3.0,
    start_padding: float = 0.3,
    end_padding: float = 0.5,
) -> tuple[float, float]:
    if not activity_samples:
        return refine_window(start_time, end_time)

    start_candidates = [
        (time, score)
        for time, score in activity_samples
        if start_time - search_radius <= time < start_time
    ]
    end_candidates = [
        (time, score)
        for time, score in activity_samples
        if end_time < time <= end_time + search_radius
    ]

    refined_start = _nearest_boundary_time(start_candidates, start_time)
    refined_end = _nearest_boundary_time(end_candidates, end_time)
    return (
        round(max(0.0, refined_start - start_padding), 2),
        round(refined_end + end_padding, 2),
    )


def _nearest_boundary_time(samples: list[tuple[float, float]], fallback: float) -> float:
    if not samples:
        return fallback
    time, _score = max(samples, key=lambda sample: sample[0])
    return time
