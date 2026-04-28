from engine import analyzer


def test_detect_candidate_windows_uses_visual_pipeline(tmp_path, monkeypatch):
    video_path = tmp_path / "match.mp4"
    video_path.write_bytes(b"not a real video but pipeline is patched")

    monkeypatch.setattr(analyzer, "build_soft_roi", lambda path: "mask")
    monkeypatch.setattr(
        analyzer,
        "compute_activity_samples",
        lambda path, mask: [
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
