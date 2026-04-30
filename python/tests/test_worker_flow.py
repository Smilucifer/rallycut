from types import SimpleNamespace
import sys

sys.modules.setdefault("cv2", SimpleNamespace())

from engine import worker


def test_worker_progress_payload_includes_runtime_telemetry(tmp_path, monkeypatch):
    video_path = tmp_path / "match.mp4"
    video_path.write_bytes(b"fake")
    ticks = iter([100.0, 100.4, 101.0, 101.5, 102.0, 103.0])

    def fake_iter(_path, progress_callback=None):
        assert progress_callback is not None
        progress_callback("roi", "ROI", 1, 4, 25.0)
        yield (10.0, 18.0)
        progress_callback("scan", "Scan", 3, 4, 75.0)

    monkeypatch.setattr(worker, "iter_candidate_windows", fake_iter)
    monkeypatch.setattr(worker, "refine_window", lambda start, end: (start, end))
    monkeypatch.setattr(worker.time, "perf_counter", lambda: next(ticks))

    progress_events = [
        event for event in worker.run_analysis_session("s1", str(video_path))
        if event["type"] == "analysis_progress"
    ]

    assert progress_events[1]["payload"]["elapsed_ms"] == 400
    assert progress_events[1]["payload"]["estimated_remaining_ms"] == 1200
    assert progress_events[1]["payload"]["discovered_clip_count"] == 0
    assert progress_events[2]["payload"]["discovered_clip_count"] == 1
    assert progress_events[2]["payload"]["first_clip_elapsed_ms"] == 1000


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
        "analysis_benchmark",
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


def test_worker_emits_analysis_benchmark_with_first_clip_timing(tmp_path, monkeypatch):
    video_path = tmp_path / "match.mp4"
    video_path.write_bytes(b"fake")
    ticks = iter([100.0, 100.2, 101.0, 101.3, 102.0])

    def fake_iter(_path, progress_callback=None):
        assert progress_callback is not None
        progress_callback("roi", "ROI", 1, 2, 10.0)
        yield (10.0, 18.0)
        progress_callback("scan", "Scanning", 2, 2, 90.0)

    monkeypatch.setattr(worker, "iter_candidate_windows", fake_iter)
    monkeypatch.setattr(worker, "refine_window", lambda start, end: (start - 0.3, end + 0.5))
    monkeypatch.setattr(worker.time, "perf_counter", lambda: next(ticks))

    events = list(worker.run_analysis_session("s1", str(video_path)))
    benchmark = next(event for event in events if event["type"] == "analysis_benchmark")

    assert benchmark["payload"]["clip_count"] == 1
    assert benchmark["payload"]["elapsed_ms"] == 1300
    assert benchmark["payload"]["first_clip_elapsed_ms"] == 1000
    assert benchmark["payload"]["stages"][0]["stage"] == "roi"
    assert benchmark["payload"]["stages"][1]["stage"] == "scan"


def test_worker_benchmark_contains_stage_labels_and_event_counts(tmp_path, monkeypatch):
    video_path = tmp_path / "match.mp4"
    video_path.write_bytes(b"fake")
    ticks = iter([10.0, 10.2, 10.8, 11.1, 12.0])

    def fake_iter(_path, progress_callback=None):
        progress_callback("roi", "ROI", 1, 2, 10.0)
        yield (10.0, 18.0)
        progress_callback("scan", "Scan", 2, 2, 90.0)

    monkeypatch.setattr(worker, "iter_candidate_windows", fake_iter)
    monkeypatch.setattr(worker, "refine_window", lambda start, end: (start - 0.2, end + 0.2))
    monkeypatch.setattr(worker.time, "perf_counter", lambda: next(ticks))

    benchmark = next(
        event for event in worker.run_analysis_session("s1", str(video_path))
        if event["type"] == "analysis_benchmark"
    )

    assert benchmark["payload"]["clip_count"] == 1
    assert benchmark["payload"]["stages"][0]["stage"] == "roi"
    assert benchmark["payload"]["stages"][0]["label"] == "ROI"
    assert benchmark["payload"]["stages"][0]["events"] == 1


def test_worker_uses_null_eta_when_percent_is_unavailable(tmp_path, monkeypatch):
    video_path = tmp_path / "match.mp4"
    video_path.write_bytes(b"fake")
    ticks = iter([50.0, 50.5, 51.0, 52.0])

    def fake_iter(_path, progress_callback=None):
        progress_callback("refine", "Refining clip 1", 1, None, None)
        yield (10.0, 18.0)

    monkeypatch.setattr(worker, "iter_candidate_windows", fake_iter)
    monkeypatch.setattr(worker, "refine_window", lambda start, end: (start, end))
    monkeypatch.setattr(worker.time, "perf_counter", lambda: next(ticks))

    progress_event = next(
        event for event in worker.run_analysis_session("s1", str(video_path))
        if event["type"] == "analysis_progress" and event["payload"]["stage"] == "refine"
    )

    assert progress_event["payload"]["estimated_remaining_ms"] is None


def test_worker_progress_message_remains_primary_runtime_label(tmp_path, monkeypatch):
    video_path = tmp_path / "match.mp4"
    video_path.write_bytes(b"fake")
    ticks = iter([20.0, 20.3, 20.9, 21.4])

    def fake_iter(_path, progress_callback=None):
        progress_callback("scan", "Scanning visual activity", 2, 5, 40.0)
        yield (10.0, 18.0)

    monkeypatch.setattr(worker, "iter_candidate_windows", fake_iter)
    monkeypatch.setattr(worker, "refine_window", lambda start, end: (start, end))
    monkeypatch.setattr(worker.time, "perf_counter", lambda: next(ticks))

    progress_event = next(
        event for event in worker.run_analysis_session("s1", str(video_path))
        if event["type"] == "analysis_progress" and event["payload"]["stage"] == "scan" and event["payload"]["message"] == "Scanning visual activity"
    )

    assert progress_event["payload"]["message"] == "Scanning visual activity"
    assert "label" not in progress_event["payload"]


def test_worker_keeps_long_candidate_windows(tmp_path, monkeypatch):
    video_path = tmp_path / "match.mp4"
    video_path.write_bytes(b"fake")

    monkeypatch.setattr(worker, "iter_candidate_windows", lambda path, progress_callback=None: iter([(10.0, 55.0)]))
    monkeypatch.setattr(worker, "refine_window", lambda start, end: (start, end))

    events = list(worker.run_analysis_session("s1", str(video_path)))
    discovered = [event for event in events if event["type"] == "clip_discovered"]

    assert len(discovered) == 1
    assert discovered[0]["payload"]["raw_start_time"] == 10.0
    assert discovered[0]["payload"]["raw_end_time"] == 55.0
