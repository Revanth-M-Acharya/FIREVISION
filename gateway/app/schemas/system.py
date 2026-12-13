"""Pydantic schemas for system health, readiness, version, and project metadata."""

from __future__ import annotations

from datetime import datetime
from typing import Literal

from pydantic import BaseModel, Field

ServiceState = Literal["registered", "running", "degraded", "stopped"]


class ServiceHealthItem(BaseModel):
    """Health report entry for an individual managed gateway service."""

    name: str = Field(description="Unique registered service identifier.")
    state: ServiceState = Field(description="Current lifecycle state.")
    critical: bool = Field(description="Whether readiness depends on this service.")
    detail: str = Field(default="ok", description="Optional diagnostic summary.")


class HealthResponse(BaseModel):
    """Gateway liveness and service health summary."""

    status: Literal["healthy", "degraded", "starting", "stopping"] = Field(
        description="Aggregate gateway liveness state.",
    )
    service: str = Field(description="Service identifier.")
    environment: str = Field(description="Active runtime environment profile.")
    uptime_seconds: float = Field(ge=0.0, description="Seconds since gateway startup completed.")
    started_at_utc: datetime | None = Field(
        default=None,
        description="UTC timestamp when startup finished.",
    )
    services: list[ServiceHealthItem] = Field(
        default_factory=list,
        description="Health state of all registered lifecycle services.",
    )


class ReadinessResponse(BaseModel):
    """Gateway readiness probe payload."""

    ready: bool = Field(description="True only when startup completed and critical services run.")
    status: Literal["ready", "not_ready"] = Field(description="Readiness status indicator.")
    critical_services_up: int = Field(ge=0, description="Running critical service count.")
    critical_services_total: int = Field(ge=0, description="Total critical service count.")
    checks: list[ServiceHealthItem] = Field(default_factory=list)


class VersionResponse(BaseModel):
    """API compatibility and runtime dependency version response."""

    service: str
    version: str
    api_version: str
    api_prefix: str
    snapshot_schema_version: str
    python_version: str
    fastapi_version: str
    pydantic_version: str
    platform: str


class ProjectMetadataResponse(BaseModel):
    """Architectural role and deployment metadata for FireVision Gateway."""

    name: str
    service_id: str
    version: str
    architecture_role: str
    site_name: str
    environment: str
    docs_enabled: bool
    openapi_url: str | None
    docs_url: str | None
    redoc_url: str | None
    description: str
    registered_services: list[str]
