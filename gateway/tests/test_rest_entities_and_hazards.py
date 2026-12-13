"""Tests for Phase 9.2 Sensors, Fire/Hazards, Victims, Robots & Firefighters REST APIs."""

from __future__ import annotations

from fastapi.testclient import TestClient


def test_sensors_and_hazards_endpoints(client: TestClient) -> None:
    sensors = client.get("/api/v1/sensors", params={"kind": "ThermalCamera"})
    assert sensors.status_code == 200
    assert len(sensors.json()["data"]) >= 1
    assert all(s["kind"] == "ThermalCamera" for s in sensors.json()["data"])

    s1 = client.get("/api/v1/sensors/1001")
    assert s1.status_code == 200
    assert s1.json()["data"]["label"] == "SMK-L1-201"
    assert client.get("/api/v1/sensors/9999").status_code == 404

    hazards = client.get("/api/v1/fire")
    assert hazards.status_code == 200
    h_data = hazards.json()["data"]
    assert h_data["fireCount"] == len(h_data["fires"])
    assert h_data["maxTemperatureC"] > 100.0

    assert client.get("/api/v1/fire/heat-cells").status_code == 200
    assert client.get("/api/v1/fire/smoke").status_code == 200
    assert client.get("/api/v1/fire/gas").status_code == 200
    assert client.get("/api/v1/fire/1").status_code == 200
    assert client.get("/api/v1/fire/404").status_code == 404


def test_victims_robots_and_firefighters_endpoints(client: TestClient) -> None:
    trapped = client.get("/api/v1/victims", params={"trapped": "true"})
    assert trapped.status_code == 200
    assert len(trapped.json()["data"]) == 1
    assert trapped.json()["data"][0]["label"] == "Occupant-01"
    assert client.get("/api/v1/victims/1").status_code == 200
    assert client.get("/api/v1/victims/99").status_code == 404

    robots = client.get("/api/v1/robots")
    assert robots.status_code == 200
    assert len(robots.json()["data"]) == 6

    patch_robot = client.patch(
        "/api/v1/robots/5",
        json={"operationalState": "EmergencyStop", "estopEngaged": True},
    )
    assert patch_robot.status_code == 200
    patched = patch_robot.json()["data"]
    assert patched["estopEngaged"] is True
    assert patched["operationalState"] == "EmergencyStop"
    assert patched["powerDrawKw"] == 0.0
    assert client.get("/api/v1/robots/99").status_code == 404

    ffs = client.get("/api/v1/firefighters", params={"floor_id": 2})
    assert ffs.status_code == 200
    assert len(ffs.json()["data"]) == 3
    assert client.get("/api/v1/firefighters/1").status_code == 200
    assert client.get("/api/v1/firefighters/99").status_code == 404
