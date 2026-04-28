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
