from engine import worker


def test_worker_still_emits_clip_lifecycle(tmp_path, monkeypatch):
    video_path = tmp_path / "match.mp4"
    video_path.write_bytes(b"fake")

    monkeypatch.setattr(worker, "detect_candidate_windows", lambda path: [(10.0, 18.0)])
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
