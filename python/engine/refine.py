from __future__ import annotations


def refine_window(start_time: float, end_time: float) -> tuple[float, float]:
    return (max(0.0, start_time - 0.25), end_time + 0.25)
