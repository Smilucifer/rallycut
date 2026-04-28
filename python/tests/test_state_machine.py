from engine.state_machine import StreamingActivitySegmenter, segment_activity


def test_segment_activity_requires_sustained_high_score():
    samples = [
        (0.0, 0.1),
        (0.2, 2.0),
        (0.4, 0.1),
        (0.6, 0.1),
    ]

    assert segment_activity(samples, enter_threshold=1.0, exit_threshold=0.4) == []


def test_segment_activity_emits_window_after_sustained_rally():
    samples = [
        (0.0, 0.1),
        (0.2, 1.2),
        (0.4, 1.3),
        (0.6, 1.1),
        (0.8, 1.4),
        (1.0, 1.2),
        (1.2, 0.2),
        (1.4, 0.2),
        (1.6, 0.2),
        (1.8, 0.2),
        (2.0, 0.2),
        (2.2, 0.2),
        (2.4, 0.2),
        (2.6, 0.2),
    ]

    assert segment_activity(samples, enter_threshold=1.0, exit_threshold=0.4) == [(0.2, 2.6)]


def test_streaming_segmenter_emits_window_as_soon_as_exit_is_confirmed():
    segmenter = StreamingActivitySegmenter(
        enter_threshold=1.0,
        exit_threshold=0.4,
        min_duration=0.5,
        merge_gap=0.0,
    )
    samples = [
        (0.0, 0.1),
        (0.2, 1.2),
        (0.4, 1.3),
        (0.6, 1.1),
        (0.8, 1.4),
        (1.0, 1.2),
        (1.2, 0.2),
        (1.4, 0.2),
        (1.6, 0.2),
        (1.8, 0.2),
        (2.0, 0.2),
        (2.2, 0.2),
        (2.4, 0.2),
    ]

    emitted = []
    for sample in samples:
        emitted.extend(segmenter.push(*sample))

    assert emitted == []
    assert segmenter.push(2.6, 0.2) == [(0.2, 2.6)]
