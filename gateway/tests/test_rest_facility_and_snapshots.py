"""Tests for Phase 9.2 Facility & Snapshot REST endpoints and digest integrity."""

from __future__ import annotations

from app.schemas.domain import DigitalTwinSnapshot
from app.services.simulation_store import compute_snapshot_integrity_digest
from fastapi.testclient import TestClient


def test_facility_endpoints_return_amc01_structure(client: TestClient) -> None:
    summary = client.get("/api/v1/facility/summary")
    assert summary.status_code == 200
    s_data = summary.json()["data"]
    assert s_data["floorCount"] == 4
    assert s_data["roomCount"] >= 20
    assert s_data["staircaseCount"] == 4
    assert s_data["elevatorCount"] == 3
    assert s_data["exitCount"] == 6

    building = client.get("/api/v1/facility").json()["data"]
    assert building["name"].startswith("ASTRAFORGE")
    assert len(building["floors"]) == 4

    rooms_f2 = client.get("/api/v1/facility/rooms", params={"floor_id": 2})
    assert rooms_f2.status_code == 200
    assert all(r["floorId"] == 2 for r in rooms_f2.json()["data"])

    room_201 = client.get("/api/v1/facility/rooms/201")
    assert room_201.status_code == 200
    assert room_201.json()["data"]["label"] == "Thermal Lab 201"

    assert client.get("/api/v1/facility/zones").status_code == 200
    assert client.get("/api/v1/facility/staircases").status_code == 200
    assert client.get("/api/v1/facility/elevators").status_code == 200
    assert client.get("/api/v1/facility/exits").status_code == 200

    missing_floor = client.get("/api/v1/facility/floors/999")
    assert missing_floor.status_code == 404
    assert missing_floor.json()["code"] == "NOT_FOUND"


def test_snapshot_endpoints_and_fnv1a_checksum_parity(client: TestClient) -> None:
    direct = client.get("/api/v1/snapshot/latest")
    assert direct.status_code == 200
    raw = direct.json()
    snap = DigitalTwinSnapshot.model_validate(raw)
    expected_digest = compute_snapshot_integrity_digest(
        incident_id=snap.incidentId,
        tick=snap.tick,
        timestamp_ms=snap.timestampMs,
        versions=snap.versions,
        mission_count=len(snap.missions),
        fire_count=len(snap.fires),
        occupant_count=len(snap.occupants),
        responder_count=len(snap.firefighters),
    )
    assert snap.checksumFnv1a == expected_digest
    assert snap.simulated is True

    enveloped = client.get("/api/v1/snapshots/latest")
    assert enveloped.status_code == 200
    assert enveloped.json()["data"]["tick"] == snap.tick

    listed = client.get("/api/v1/snapshots", params={"offset": 0, "limit": 5})
    assert listed.status_code == 200
    assert len(listed.json()["data"]) == 5

    tick15 = client.get("/api/v1/snapshots/15")
    assert tick15.status_code == 200
    assert tick15.json()["data"]["tick"] == 15

    out_of_bounds = client.get("/api/v1/snapshots/999")
    assert out_of_bounds.status_code == 404
    assert out_of_bounds.json()["code"] == "NOT_FOUND"
