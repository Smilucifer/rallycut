from engine.activity import _iter_smoothed_samples, adaptive_thresholds, median_smooth


def test_adaptive_thresholds_use_median_and_mad():
    enter, exit = adaptive_thresholds([0.1, 0.1, 0.2, 1.0, 1.2])

    assert enter > exit
    assert exit > 0.2


def test_median_smooth_removes_single_sample_spike():
    smoothed = median_smooth([0.1, 0.1, 10.0, 0.1, 0.1], window_size=3)

    assert smoothed[2] == 0.1


def test_iter_smoothed_samples_emits_before_source_is_exhausted():
    consumed = []

    def source():
        for sample in [(0.0, 0.1), (0.2, 0.1), (0.4, 2.0), (0.6, 0.1), (0.8, 0.1)]:
            consumed.append(sample)
            yield sample

    iterator = _iter_smoothed_samples(source(), window_size=3)

    assert next(iterator) == (0.0, 0.1)
    assert len(consumed) == 2
