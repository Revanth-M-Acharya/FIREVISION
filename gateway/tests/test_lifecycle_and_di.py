"""Tests for ServiceRegistry startup/shutdown order, DI, and degraded readiness."""

from __future__ import annotations

import pytest
from app.core.config import load_settings
from app.main import create_app
from app.schemas.system import ServiceHealthItem
from app.services.base import ServiceRegistry
from fastapi.testclient import TestClient


class _StubService:
    def __init__(self, name: str, events: list[str], *, critical: bool = True) -> None:
        self._name = name
        self._events = events
        self._critical = critical
        self.state = "registered"

    @property
    def service_name(self) -> str:
        return self._name

    @property
    def is_critical(self) -> bool:
        return self._critical

    async def start(self) -> None:
        self._events.append(f"start:{self._name}")
        self.state = "running"

    async def stop(self) -> None:
        self._events.append(f"stop:{self._name}")
        self.state = "stopped"

    def health_status(self) -> ServiceHealthItem:
        return ServiceHealthItem(
            name=self._name,
            state="degraded" if self.state == "degraded" else "running",
            critical=self._critical,
        )


@pytest.mark.anyio
async def test_registry_starts_in_order_and_stops_in_reverse() -> None:
    events: list[str] = []
    registry = ServiceRegistry()
    registry.register(_StubService("alpha", events))
    registry.register(_StubService("beta", events))

    await registry.start_all()
    await registry.stop_all()

    assert events == ["start:alpha", "start:beta", "stop:beta", "stop:alpha"]


def test_registry_rejects_duplicate_service_names() -> None:
    events: list[str] = []
    registry = ServiceRegistry()
    registry.register(_StubService("alpha", events))
    with pytest.raises(ValueError, match="already registered"):
        registry.register(_StubService("alpha", events))


def test_readiness_returns_503_when_critical_service_degraded() -> None:
    app = create_app(load_settings(env="testing"))
    degraded_stub = _StubService("qnx-link", [], critical=True)
    app.state.registry.register(degraded_stub)

    with TestClient(app) as client:
        degraded_stub.state = "degraded"
        ready_resp = client.get("/api/v1/ready")
        assert ready_resp.status_code == 503
        assert ready_resp.json()["ok"] is False
        assert ready_resp.json()["data"]["status"] == "not_ready"

        health_resp = client.get("/api/v1/health")
        assert health_resp.status_code == 200
        assert health_resp.json()["data"]["status"] == "degraded"
