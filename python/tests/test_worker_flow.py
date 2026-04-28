from engine import worker


def test_worker_still_emits_clip_lifecycle(tmp_path, monkeypatch):
    video_path = tmp_path / "match.mp4"
    video_path.write_bytes(b"fake")

    monkeypatch.setattr(worker, "iter_candidate_windows", lambda path, progress_callback=None: iter([(10.0, 18.0)]))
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

    def fake_iter(_path, progress_callback=None):
        assert progress_callback is not None
        progress_callback("scan", "Building activity map", 1, 2, 25.0)
        progress_callback("scan", "Scanning visual activity", 2, 2, 90.0)
        yield (10.0, 18.0)

    monkeypatch.setattr(worker, "iter_candidate_windows", fake_iter)
    monkeypatch.setattr(worker, "refine_window", lambda start, end: (9.7, 18.5))

    events = list(worker.run_analysis_session("s1", str(video_path)))
    progress_payloads = [
        event["payload"]
        for event in events
        if event["type"] == "analysis_progress"
    ]

    assert any(payload["percent"] == 25.0 for payload in progress_payloads)
    assert any(payload["percent"] == 90.0 for payload in progress_payloads)


def test_worker_emits_first_clip_before_detection_finishes(tmp_path, monkeypatch):
    video_path = tmp_path / "match.mp4"
    video_path.write_bytes(b"fake")

    def fake_iter(_path, progress_callback=None):
        assert progress_callback is not None
        progress_callback("scan", "First rally ended", 1, 3, 40.0)
        yield (10.0, 18.0)
        progress_callback("scan", "Still scanning", 2, 3, 70.0)
        yield (30.0, 36.0)

    monkeypatch.setattr(worker, "iter_candidate_windows", fake_iter)
    monkeypatch.setattr(worker, "refine_window", lambda start, end: (start - 0.3, end + 0.5))

    events = list(worker.run_analysis_session("s1", str(video_path)))
    event_types = [event["type"] for event in events]
    first_clip_index = event_types.index("clip_discovered")
    later_scan_index = next(
        index
        for index, event in enumerate(events)
        if event["type"] == "analysis_progress" and event["payload"]["percent"] == 70.0
    )
    completed_index = event_types.index("analysis_completed")

    assert first_clip_index < later_scan_index
    assert first_clip_index < completed_index
    assert events[completed_index]["payload"]["clip_count"] == 2
