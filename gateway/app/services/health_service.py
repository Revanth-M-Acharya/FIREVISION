"""Gateway health, uptime, and readiness aggregation service."""

from __future__ import annotations

import time
from datetime import UTC, datetime

from app.core.config import GatewaySettings
from app.core.metadata import ProjectMetadata
from app.schemas.system import (
    HealthResponse,
    ReadinessResponse,
    ServiceHealthItem,
    ServiceState,
)
from app.services.base import ServiceRegistry


class HealthService:
    """Computes liveness, readiness, and uptime without blocking event loops."""

    def __init__(
        self,
        *,
        settings: GatewaySettings,
        metadata: ProjectMetadata,
        registry: ServiceRegistry,
    ) -> None:
        self._settings = settings
        self._metadata = metadata
        self._registry = registry
        self._state: ServiceState = "registered"
        self._started_monotonic: float | None = None
        self._started_at_utc: datetime | None = None

    @property
    def service_name(self) -> str:
        return "health"

    @property
    def is_critical(self) -> bool:
        return True

    async def start(self) -> None:
        self._started_monotonic = time.monotonic()
        self._started_at_utc = datetime.now(tz=UTC)
        self._state = "running"

    async def stop(self) -> None:
        self._state = "stopped"

    def health_status(self) -> ServiceHealthItem:
        return ServiceHealthItem(
            name=self.service_name,
            state=self._state,
            critical=self.is_critical,
            detail="liveness & readiness evaluator operational"
            if self._state == "running"
            else "stopped",
        )

    def get_health(self) -> HealthResponse:
        """Return aggregate gateway liveness and service health list."""
        checks = self._registry.snapshot_health()
        degraded = any(item.critical and item.state != "running" for item in checks)
        uptime = (
            max(0.0, time.monotonic() - self._started_monotonic)
            if self._started_monotonic is not None
            else 0.0
        )
        return HealthResponse(
            status="degraded" if degraded else "healthy",
            service=self._metadata.service_id,
            environment=self._settings.env,
            uptime_seconds=round(uptime, 3),
            started_at_utc=self._started_at_utc,
            services=checks,
        )

    def get_readiness(self) -> ReadinessResponse:
        """Evaluate readiness based on critical registered services."""
        checks = self._registry.snapshot_health()
        critical = [c for c in checks if c.critical]
        up_count = sum(1 for c in critical if c.state == "running")
        ready = len(critical) > 0 and up_count == len(critical)
        return ReadinessResponse(
            ready=ready,
            status="ready" if ready else "not_ready",
            critical_services_up=up_count,
            critical_services_total=len(critical),
            checks=checks,
        )
