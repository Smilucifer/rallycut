from engine.refine import refine_window_from_activity


def test_refine_window_uses_activity_valleys_and_padding():
    samples = [
        (8.0, 0.1),
        (8.5, 0.1),
        (9.0, 0.2),
        (9.5, 1.0),
        (10.0, 1.2),
        (11.0, 1.1),
        (12.0, 0.2),
        (12.5, 0.1),
    ]

    start, end = refine_window_from_activity(9.5, 12.0, samples, search_radius=2.0)

    assert start == 8.7
    assert end == 13.0
