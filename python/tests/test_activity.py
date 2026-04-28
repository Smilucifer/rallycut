from engine.activity import adaptive_thresholds, median_smooth


def test_adaptive_thresholds_use_median_and_mad():
    enter, exit = adaptive_thresholds([0.1, 0.1, 0.2, 1.0, 1.2])

    assert enter > exit
    assert exit > 0.2


def test_median_smooth_removes_single_sample_spike():
    smoothed = median_smooth([0.1, 0.1, 10.0, 0.1, 0.1], window_size=3)

    assert smoothed[2] == 0.1
