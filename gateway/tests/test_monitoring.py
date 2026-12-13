"""Tests for Phase 9.8 Monitoring Layer: stress timing, CPU/RAM metrics, FPS & structured logs."""

from __future__ import annotations

import json
import logging

from app.core.logging import StructuredJsonFormatter, get_logger, request_id_ctx
from fastapi.testclient import TestClient


def test_stress_api_and_ws_timing_counters_and_fps(client: TestClient) -> None:
    # Burst 120 REST calls + 3 error responses
    for i in range(117):
        resp = client.get("/api/v1/sensors" if i % 2 == 0 else "/api/v1/statistics")
        assert resp.status_code == 200
        assert float(resp.headers["X-Process-Time-Ms"]) >= 0.0

    for _ in range(3):
        err = client.get("/api/v1/sensors/99999")
        assert err.status_code == 404

    # Trigger WS fan-out publishing across all topics to exercise WS timing telemetry
    with client.websocket_connect("/api/v1/ws/topics/fire?compress=false"):
        step = client.post("/api/v1/simulation/step", json={"steps": 1})
        assert step.status_code == 200

    # Report client FPS samples cleanly
    fps_inputs = [58.0, 60.0, 62.0, 56.0, 64.0]
    for val in fps_inputs:
        fps_resp = client.post(
            "/api/v1/monitoring/fps",
            json={
                "fps": val,
                "frameTimeMs": round(1000.0 / val, 2),
                "clientId": "eoc-display-1",
                "activeCamera": "DroneView",
            },
        )
        assert fps_resp.status_code == 200

    counters_resp = client.get("/api/v1/monitoring/counters")
    assert counters_resp.status_code == 200
    counters = counters_resp.json()["data"]

    api = counters["apiTiming"]
    assert api["totalRequests"] >= 126
    assert api["errorRequests"] == 3
    assert 0.0 <= api["minMs"] <= api["p50Ms"] <= api["p95Ms"] <= api["maxMs"]
    assert len(api["topRoutes"]) >= 2

    ws = counters["wsTiming"]
    assert ws["publishSamples"] >= 11
    assert ws["avgPublishMs"] >= 0.0
    assert ws["maxPublishMs"] >= ws["avgPublishMs"]

    fps = counters["fpsTelemetry"]
    assert fps["samples"] == 5
    assert fps["avgFps"] == 60.0
    assert fps["minFps"] == 56.0
    assert fps["maxFps"] == 64.0
    assert fps["lastClientId"] == "eoc-display-1"


def test_system_resources_diagnostics_and_health_dashboard(client: TestClient) -> None:
    res_resp = client.get("/api/v1/monitoring/resources")
    assert res_resp.status_code == 200
    res = res_resp.json()["data"]
    assert res["pid"] > 0
    assert res["rssMemoryMb"] > 0.0
    assert res["cpuUserSeconds"] >= 0.0
    assert res["activeThreads"] >= 1
    assert len(res["gcGenerationCounts"]) == 3

    diag_resp = client.get("/api/v1/monitoring/diagnostics")
    assert diag_resp.status_code == 200
    diag = diag_resp.json()["data"]
    assert diag["overallStatus"] == "healthy"
    assert all(chk["status"] == "pass" for chk in diag["checks"])

    dash_resp = client.get("/api/v1/monitoring/dashboard")
    assert dash_resp.status_code == 200
    dash = dash_resp.json()["data"]
    assert dash["status"] == "healthy"
    assert dash["configProfile"] == "testing"
    assert len(dash["services"]) >= 7


def test_structured_logging_capture_filtering_and_json_format(client: TestClient) -> None:
    logger = get_logger("test.audit")
    tok = request_id_ctx.set("req-mon-999")
    try:
        logger.info("Nominal monitoring info check")
        logger.warning("Simulated high thermal alert warning")
    finally:
        request_id_ctx.reset(tok)

    warn_logs = client.get(
        "/api/v1/monitoring/logs",
        params={"level": "WARNING", "limit": 10},
    )
    assert warn_logs.status_code == 200
    entries = warn_logs.json()["data"]
    assert any(
        entry["level"] == "WARNING"
        and entry["requestId"] == "req-mon-999"
        and "high thermal alert" in entry["message"]
        for entry in entries
    )

    formatter = StructuredJsonFormatter(service_id="firevision-gateway", environment="testing")
    rec = logging.LogRecord(
        name="firevision.test",
        level=logging.INFO,
        pathname=__file__,
        lineno=1,
        msg="Structured JSON verified",
        args=(),
        exc_info=None,
    )
    parsed = json.loads(formatter.format(rec))
    assert parsed["service"] == "firevision-gateway"
    assert parsed["level"] == "INFO"
    assert parsed["message"] == "Structured JSON verified"
