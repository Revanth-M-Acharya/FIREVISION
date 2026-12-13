"""Tests for Phase 9.4 Digital Twin Synchronization Engine."""

from __future__ import annotations

from fastapi.testclient import TestClient


def test_sync_version_diff_and_unchanged_static_building(client: TestClient) -> None:
    vec = client.get("/api/v1/sync/version")
    assert vec.status_code == 200
    v_data = vec.json()["data"]
    assert v_data["snapshotId"].startswith("snap-INC-2026-GW-0901-v13-t12-")
    assert v_data["snapshotVersion"] == 13
    assert v_data["replayMode"] is False

    delta_resp = client.get("/api/v1/sync/delta", params={"from_tick": 10, "to_tick": 14})
    assert delta_resp.status_code == 200
    delta = delta_resp.json()["data"]
    assert "building" in delta["unchangedDomains"]
    assert "fires" in delta["changedDomains"]
    assert "building" not in delta["patch"]
    assert delta["sizeSavingsRatio"] > 0.35

    # Backward diff rejected outside Replay Mode
    bad_delta = client.get("/api/v1/sync/delta", params={"from_tick": 15, "to_tick": 10})
    assert bad_delta.status_code == 400


def test_clock_sync_replay_alignment_and_consistency_validation(client: TestClient) -> None:
    clock_resp = client.get("/api/v1/sync/clock", params={"client_ms": 1765620012000})
    assert clock_resp.status_code == 200
    c_data = clock_resp.json()["data"]
    assert c_data["replayTick"] == 12
    assert c_data["serverUtcMs"] > 0

    for tick in (0, 12, 39):
        val_resp = client.get("/api/v1/sync/validate", params={"tick": tick})
        assert val_resp.status_code == 200
        report = val_resp.json()["data"]
        assert report["valid"] is True
        assert report["checksumVerified"] is True
        assert report["timestampMonotonic"] is True
        assert report["versionsMonotonic"] is True
        assert report["metricsAligned"] is True
        assert report["replayAligned"] is True

    # Seek replay -> verify clock & version reflect single source of truth immediately
    seek_resp = client.post("/api/v1/replay/control", json={"action": "seek", "tick": 25})
    assert seek_resp.status_code == 200
    assert client.get("/api/v1/sync/version").json()["data"]["tick"] == 25
    assert client.get("/api/v1/sync/version").json()["data"]["replayMode"] is True
    assert client.get("/api/v1/sync/clock").json()["data"]["replayTick"] == 25


def test_conflict_detection_and_reconciliation_strategies(client: TestClient) -> None:
    auth_vec = client.get("/api/v1/sync/version").json()["data"]

    in_sync = client.post(
        "/api/v1/sync/reconcile",
        json={
            "clientSnapshotId": auth_vec["snapshotId"],
            "expectedVersion": auth_vec["snapshotVersion"],
            "clientTick": auth_vec["tick"],
        },
    )
    assert in_sync.status_code == 200
    assert in_sync.json()["data"]["conflict"] is False
    assert in_sync.json()["data"]["strategy"] == "in_sync"

    # Client at tick 8 vs server at tick 12 -> delta_catchup
    catchup = client.post(
        "/api/v1/sync/reconcile",
        json={"clientSnapshotId": "snap-old-t8", "expectedVersion": 9, "clientTick": 8},
    )
    assert catchup.status_code == 200
    c_body = catchup.json()["data"]
    assert c_body["conflict"] is True
    assert c_body["strategy"] == "delta_catchup"
    assert c_body["delta"]["fromTick"] == 8
    assert c_body["delta"]["toTick"] == 12

    # Unrecoverable / wildly diverged state -> full_resync_required
    resync = client.post(
        "/api/v1/sync/reconcile",
        json={"clientSnapshotId": "snap-corrupt", "expectedVersion": 1, "clientTick": 999},
    )
    assert resync.status_code == 200
    assert resync.json()["data"]["strategy"] == "full_resync_required"

    status = client.get("/api/v1/sync/status").json()["data"]
    assert status["singleSourceOfTruthEnforced"] is True
    assert status["conflictsDetected"] >= 2
