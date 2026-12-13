"""Dependency providers backed by FastAPI application state."""

from __future__ import annotations

from typing import cast

from fastapi import Request

from app.core.config import GatewaySettings
from app.core.logging import request_id_ctx
from app.core.metadata import ProjectMetadata
from app.services.base import ServiceRegistry
from app.services.health_service import HealthService


def get_settings(request: Request) -> GatewaySettings:
    """Inject active GatewaySettings stored on app.state."""
    return cast(GatewaySettings, request.app.state.settings)


def get_metadata(request: Request) -> ProjectMetadata:
    """Inject immutable ProjectMetadata stored on app.state."""
    return cast(ProjectMetadata, request.app.state.metadata)


def get_registry(request: Request) -> ServiceRegistry:
    """Inject active ServiceRegistry managing service lifecycle."""
    return cast(ServiceRegistry, request.app.state.registry)


def get_health_service(request: Request) -> HealthService:
    """Inject registered HealthService instance from app.state."""
    return cast(HealthService, request.app.state.health_service)


def get_request_id() -> str:
    """Return active correlation request identifier."""
    return request_id_ctx.get()
