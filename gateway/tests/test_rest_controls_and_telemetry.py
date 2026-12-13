"""Tests for Camera, Replay, Timeline, Simulation, Config, Telemetry & OpenAPI."""

from __future__ import annotations

from fastapi.testclient import TestClient


def test_camera_and_replay_control_endpoints(client: TestClient) -> None:
    cam_get = client.get("/api/v1/camera")
    assert cam_get.status_code == 200
    assert cam_get.json()["data"]["preset"] == "Isometric"

    cam_put = client.put(
        "/api/v1/camera",
        json={"preset": "DroneView", "selectedFloorId": 2, "selectedRoomId": 203},
    )
    assert cam_put.status_code == 200
    assert cam_put.json()["data"]["preset"] == "DroneView"
    assert cam_put.json()["data"]["selectedRoomId"] == 203

    bad_cam = client.put("/api/v1/camera", json={"selectedRoomId": 9999})
    assert bad_cam.status_code == 404

    cam_reset = client.post("/api/v1/camera/reset")
    assert cam_reset.status_code == 200
    assert cam_reset.json()["data"]["preset"] == "Isometric"

    seek = client.post("/api/v1/replay/control", json={"action": "seek", "tick": 20})
    assert seek.status_code == 200
    assert seek.json()["data"]["replayMode"] is True
    assert seek.json()["data"]["currentTick"] == 20

    bad_seek = client.post("/api/v1/replay/control", json={"action": "seek", "tick": 999})
    assert bad_seek.status_code == 400
    assert bad_seek.json()["code"] == "BAD_REQUEST"

    bm = client.post("/api/v1/replay/bookmarks", json={"tick": 20, "label": "E-Stop check"})
    assert bm.status_code == 201
    assert len(client.get("/api/v1/replay/bookmarks").json()["data"]) >= 2

    # Simulation step conflicts while Replay Mode is active -> 409 CONFLICT
    conflict = client.post("/api/v1/simulation/step", json={"steps": 1})
    assert conflict.status_code == 409
    assert conflict.json()["code"] == "CONFLICT"

    reset_replay = client.post("/api/v1/replay/control", json={"action": "reset"})
    assert reset_replay.status_code == 200
    assert reset_replay.json()["data"]["replayMode"] is False


def test_simulation_timeline_config_and_telemetry_endpoints(client: TestClient) -> None:
    sim_step = client.post("/api/v1/simulation/step", json={"steps": 3})
    assert sim_step.status_code == 200
    assert sim_step.json()["data"]["currentTick"] == 15

    sim_mode = client.post("/api/v1/simulation/mode", json={"running": True, "tickRateHz": 20.0})
    assert sim_mode.status_code == 200
    assert sim_mode.json()["data"]["running"] is True
    assert sim_mode.json()["data"]["tickRateHz"] == 20.0

    timeline = client.get("/api/v1/timeline", params={"severity": "Critical"})
    assert timeline.status_code == 200
    assert len(timeline.json()["data"]) >= 1

    cfg = client.patch("/api/v1/configuration", json={"siteName": "ASTRAFORGE AMC-01-EAST"})
    assert cfg.status_code == 200
    assert cfg.json()["data"]["siteName"] == "ASTRAFORGE AMC-01-EAST"

    bad_cfg = client.patch("/api/v1/configuration", json={"telemetryRateHz": 120.0})
    assert bad_cfg.status_code == 422

    stats = client.get("/api/v1/statistics")
    assert stats.status_code == 200
    assert stats.json()["data"]["totalFloors"] == 4
    assert stats.json()["data"]["runningRobots"] >= 0

    metrics = client.get("/api/v1/metrics")
    assert metrics.status_code == 200
    assert metrics.json()["data"]["archiveFramesAvailable"] == 40
    assert metrics.json()["data"]["totalRestRequestsServed"] > 0

    status_resp = client.get("/api/v1/system/status")
    assert status_resp.status_code == 200
    assert "twin_state" in status_resp.json()["data"]["registeredServices"]

    openapi = client.get("/openapi.json").json()
    for path in (
        "/api/v1/facility",
        "/api/v1/snapshot/latest",
        "/api/v1/sensors",
        "/api/v1/fire",
        "/api/v1/victims",
        "/api/v1/robots",
        "/api/v1/firefighters",
        "/api/v1/camera",
        "/api/v1/replay",
        "/api/v1/timeline",
        "/api/v1/simulation",
        "/api/v1/configuration",
        "/api/v1/system/status",
        "/api/v1/statistics",
        "/api/v1/metrics",
    ):
        assert path in openapi["paths"], f"Missing OpenAPI path: {path}"
