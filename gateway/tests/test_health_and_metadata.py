"""Tests for health, readiness, version, metadata, and OpenAPI schema."""

from __future__ import annotations

from app.core.config import load_settings
from app.main import create_app
from fastapi.testclient import TestClient


def test_root_and_versioned_health_endpoints(client: TestClient) -> None:
    for path in ("/health", "/api/v1/health"):
        resp = client.get(path)
        assert resp.status_code == 200
        body = resp.json()
        assert body["ok"] is True
        assert body["data"]["status"] == "healthy"
        assert body["data"]["environment"] == "testing"
        assert any(svc["name"] == "health" for svc in body["data"]["services"])
        assert resp.headers.get("X-Request-ID")


def test_readiness_version_and_metadata_endpoints(client: TestClient) -> None:
    ready_resp = client.get("/api/v1/ready")
    assert ready_resp.status_code == 200
    assert ready_resp.json()["data"]["ready"] is True

    ver_resp = client.get("/api/v1/version")
    assert ver_resp.status_code == 200
    ver_data = ver_resp.json()["data"]
    assert ver_data["service"] == "firevision-gateway"
    assert ver_data["version"] == "0.9.1"
    assert ver_data["snapshot_schema_version"] == "1.0.0"

    meta_resp = client.get("/api/v1/metadata")
    assert meta_resp.status_code == 200
    meta_data = meta_resp.json()["data"]
    assert meta_data["architecture_role"] == "non-safety-critical-bridge"
    assert meta_data["site_name"] == "ASTRAFORGE AMC-01"
    assert "health" in meta_data["registered_services"]


def test_openapi_schema_and_docs_available_when_enabled(client: TestClient) -> None:
    schema_resp = client.get("/openapi.json")
    assert schema_resp.status_code == 200
    schema = schema_resp.json()
    assert "/api/v1/health" in schema["paths"]
    assert "/api/v1/version" in schema["paths"]
    assert "/api/v1/metadata" in schema["paths"]

    docs_resp = client.get("/docs")
    assert docs_resp.status_code == 200


def test_docs_disabled_hides_openapi_and_swagger() -> None:
    app = create_app(load_settings(env="production", docs_enabled=False))
    with TestClient(app) as prod_client:
        assert prod_client.get("/openapi.json").status_code == 404
        assert prod_client.get("/docs").status_code == 404
        assert prod_client.get("/health").status_code == 200
