from engine import worker


def test_worker_still_emits_clip_lifecycle(tmp_path, monkeypatch):
    video_path = tmp_path / "match.mp4"
    video_path.write_bytes(b"fake")

    monkeypatch.setattr(worker, "detect_candidate_windows", lambda path, progress_callback=None: [(10.0, 18.0)])
    monkeypatch.setattr(worker, "refine_window", lambda start, end: (9.7, 18.5))

    events = list(worker.run_analysis_session("s1", str(video_path)))

    assert [event["type"] for event in events] == [
        "analysis_progress",
        "clip_discovered",
        "clip_refined",
        "analysis_progress",
        "analysis_completed",
    ]
    assert events[1]["payload"]["raw_start_time"] == 10.0
    assert events[2]["payload"]["effective_start_time"] == 9.7


def test_worker_streams_scan_progress_during_detection(tmp_path, monkeypatch):
    video_path = tmp_path / "match.mp4"
    video_path.write_bytes(b"fake")

    def fake_detect(_path, progress_callback=None):
        assert progress_callback is not None
        progress_callback("scan", "Building activity map", 1, 2, 25.0)
        progress_callback("scan", "Scanning visual activity", 2, 2, 90.0)
        return [(10.0, 18.0)]

    monkeypatch.setattr(worker, "detect_candidate_windows", fake_detect)
    monkeypatch.setattr(worker, "refine_window", lambda start, end: (9.7, 18.5))

    events = list(worker.run_analysis_session("s1", str(video_path)))
    progress_payloads = [
        event["payload"]
        for event in events
        if event["type"] == "analysis_progress"
    ]

    assert any(payload["percent"] == 25.0 for payload in progress_payloads)
    assert any(payload["percent"] == 90.0 for payload in progress_payloads)
