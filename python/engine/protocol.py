from __future__ import annotations


def progress_event(
    session_id: str,
    stage: str,
    message: str,
    current: int | None,
    total: int | None,
    percent: float | None,
    *,
    elapsed_ms: int | None = None,
    estimated_remaining_ms: int | None = None,
    discovered_clip_count: int | None = None,
    first_clip_elapsed_ms: int | None = None,
) -> dict:
    return {
        "type": "analysis_progress",
        "session_id": session_id,
        "payload": {
            "stage": stage,
            "message": message,
            "current": current,
            "total": total,
            "percent": percent,
            "elapsed_ms": elapsed_ms,
            "estimated_remaining_ms": estimated_remaining_ms,
            "discovered_clip_count": discovered_clip_count,
            "first_clip_elapsed_ms": first_clip_elapsed_ms,
        },
    }


def clip_discovered_event(
    session_id: str,
    clip_id: str,
    sequence_index: int,
    start_time: float,
    end_time: float,
    confidence: float | None = None,
    label: str | None = None,
) -> dict:
    return {
        "type": "clip_discovered",
        "session_id": session_id,
        "payload": {
            "clip_id": clip_id,
            "sequence_index": sequence_index,
            "raw_start_time": start_time,
            "raw_end_time": end_time,
            "effective_start_time": start_time,
            "effective_end_time": end_time,
            "confidence": confidence,
            "label": label,
        },
    }


def clip_refined_event(
    session_id: str,
    clip_id: str,
    refined_start: float,
    refined_end: float,
) -> dict:
    return {
        "type": "clip_refined",
        "session_id": session_id,
        "payload": {
            "clip_id": clip_id,
            "effective_start_time": refined_start,
            "effective_end_time": refined_end,
        },
    }


def analysis_completed_event(session_id: str, clip_count: int) -> dict:
    return {
        "type": "analysis_completed",
        "session_id": session_id,
        "payload": {
            "clip_count": clip_count,
        },
    }


def analysis_benchmark_event(
    session_id: str,
    elapsed_ms: int,
    first_clip_elapsed_ms: int | None,
    clip_count: int,
    stages: list[dict],
) -> dict:
    return {
        "type": "analysis_benchmark",
        "session_id": session_id,
        "payload": {
            "elapsed_ms": elapsed_ms,
            "first_clip_elapsed_ms": first_clip_elapsed_ms,
            "clip_count": clip_count,
            "stages": stages,
        },
    }


def analysis_failed_event(session_id: str, error: str) -> dict:
    return {
        "type": "analysis_failed",
        "session_id": session_id,
        "payload": {
            "error": error,
        },
    }
