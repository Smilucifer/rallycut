from engine import analyzer


def test_detect_candidate_windows_uses_visual_pipeline(tmp_path, monkeypatch):
    video_path = tmp_path / "match.mp4"
    video_path.write_bytes(b"not a real video but pipeline is patched")

    monkeypatch.setattr(analyzer, "build_soft_roi", lambda path, progress_callback=None: "mask")
    monkeypatch.setattr(
        analyzer,
        "compute_activity_samples",
        lambda path, mask, progress_callback=None: [
            (0.0, 0.1),
            (0.2, 2.0),
            (0.4, 2.0),
            (0.6, 2.0),
            (0.8, 2.0),
            (1.0, 2.0),
            (1.2, 0.1),
            (1.4, 0.1),
            (1.6, 0.1),
            (1.8, 0.1),
            (2.0, 0.1),
            (2.2, 0.1),
            (2.4, 0.1),
            (2.6, 0.1),
        ],
    )
    monkeypatch.setattr(analyzer, "adaptive_thresholds", lambda scores: (1.0, 0.4))

    assert analyzer.detect_candidate_windows(str(video_path), min_duration=0.5) == [(0.2, 2.6)]


def test_detect_candidate_windows_forwards_progress_callback(tmp_path, monkeypatch):
    video_path = tmp_path / "match.mp4"
    video_path.write_bytes(b"fake")
    calls = []

    def fake_roi(_path, progress_callback=None):
        progress_callback("roi", "ROI", 1, 2, 20.0)
        return "mask"

    def fake_activity(_path, _mask, progress_callback=None):
        progress_callback("scan", "Activity", 2, 2, 80.0)
        return [
            (0.0, 0.1),
            (0.2, 2.0),
            (0.4, 2.0),
            (0.6, 2.0),
            (0.8, 2.0),
            (1.0, 2.0),
            (1.2, 0.1),
            (1.4, 0.1),
            (1.6, 0.1),
            (1.8, 0.1),
            (2.0, 0.1),
            (2.2, 0.1),
            (2.4, 0.1),
            (2.6, 0.1),
        ]

    monkeypatch.setattr(analyzer, "build_soft_roi", fake_roi)
    monkeypatch.setattr(analyzer, "compute_activity_samples", fake_activity)
    monkeypatch.setattr(analyzer, "adaptive_thresholds", lambda scores: (1.0, 0.4))

    analyzer.detect_candidate_windows(
        str(video_path),
        min_duration=0.5,
        progress_callback=lambda *args: calls.append(args),
    )

    assert calls == [
        ("roi", "ROI", 1, 2, 20.0),
        ("scan", "Activity", 2, 2, 80.0),
        ("segment", "Segmenting rally candidates", 95, 100, 95.0),
    ]


def test_iter_candidate_windows_yields_before_activity_source_finishes(tmp_path, monkeypatch):
    video_path = tmp_path / "match.mp4"
    video_path.write_bytes(b"fake")
    consumed = []

    def fake_samples(_path, _mask, progress_callback=None):
        for sample in [
            (0.0, 0.1),
            (0.2, 0.1),
            (0.4, 1.2),
            (0.6, 1.3),
            (0.8, 1.1),
            (1.0, 1.4),
            (1.2, 1.2),
            (1.4, 0.2),
            (1.6, 0.2),
            (1.8, 0.2),
            (2.0, 0.2),
            (2.2, 0.2),
            (2.4, 0.2),
            (2.6, 0.2),
            (2.8, 0.2),
            (3.0, 0.2),
            (3.2, 0.1),
            (3.4, 0.1),
        ]:
            consumed.append(sample)
            yield sample

    monkeypatch.setattr(analyzer, "build_soft_roi", lambda path, progress_callback=None, **kwargs: "mask")
    monkeypatch.setattr(analyzer, "iter_activity_samples", fake_samples)
    monkeypatch.setattr(analyzer, "adaptive_thresholds", lambda scores: (1.0, 0.4))

    iterator = analyzer.iter_candidate_windows(
        str(video_path),
        min_duration=0.5,
        calibration_sample_count=2,
    )

    assert next(iterator) == (0.4, 2.8)
    assert len(consumed) < 18


def test_iter_candidate_windows_uses_short_roi_warmup(tmp_path, monkeypatch):
    video_path = tmp_path / "match.mp4"
    video_path.write_bytes(b"fake")
    roi_kwargs = {}

    def fake_roi(_path, progress_callback=None, **kwargs):
        roi_kwargs.update(kwargs)
        return "mask"

    monkeypatch.setattr(analyzer, "build_soft_roi", fake_roi)
    monkeypatch.setattr(analyzer, "iter_activity_samples", lambda path, mask, progress_callback=None: iter([]))

    list(analyzer.iter_candidate_windows(str(video_path)))

    assert roi_kwargs["max_samples"] == 45
