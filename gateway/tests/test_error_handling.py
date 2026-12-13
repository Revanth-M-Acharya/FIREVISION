"""Tests for standardized ErrorEnvelope responses and Request-ID correlation."""

from __future__ import annotations

from app.core.config import load_settings
from app.core.errors import ServiceUnavailableError
from app.main import create_app
from fastapi import APIRouter
from fastapi.testclient import TestClient


def test_404_returns_standardized_error_envelope(client: TestClient) -> None:
    resp = client.get("/api/v1/does-not-exist", headers={"X-Request-ID": "req-abc-123"})
    assert resp.status_code == 404
    assert resp.headers["X-Request-ID"] == "req-abc-123"
    body = resp.json()
    assert body["code"] == "NOT_FOUND"
    assert body["request_id"] == "req-abc-123"
    assert "timestamp_utc" in body


def test_gateway_exception_and_validation_error_envelopes() -> None:
    app = create_app(load_settings(env="testing"))
    probe_router = APIRouter()

    @probe_router.get("/_test/unavailable")
    async def trigger_unavailable() -> dict[str, str]:
        raise ServiceUnavailableError("QNX IPC bridge unreachable")

    @probe_router.get("/_test/typed/{item_id}")
    async def typed_param(item_id: int) -> dict[str, int]:
        return {"item_id": item_id}

    app.include_router(probe_router)

    with TestClient(app) as client:
        err_resp = client.get("/_test/unavailable")
        assert err_resp.status_code == 503
        assert err_resp.json()["code"] == "SERVICE_UNAVAILABLE"

        val_resp = client.get("/_test/typed/not-an-int")
        assert val_resp.status_code == 422
        val_body = val_resp.json()
        assert val_body["code"] == "VALIDATION_ERROR"
        assert len(val_body["details"]) == 1
        assert val_body["details"][0]["field"] == "path.item_id"
