"""Dependency providers backed by FastAPI application state."""

from __future__ import annotations

from typing import cast

from fastapi import Request

from app.core.config import GatewaySettings
from app.core.logging import request_id_ctx
from app.core.metadata import ProjectMetadata
from app.services.base import ServiceRegistry
from app.services.config_service import ConfigurationService
from app.services.health_service import HealthService
from app.services.monitoring_service import MonitoringService
from app.services.qnx_bridge import QnxGatewayBridgeService
from app.services.simulation_store import TwinStateService
from app.services.sync_manager import SynchronizationManagerService
from app.services.ws_manager import StreamHubService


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


def get_twin_service(request: Request) -> TwinStateService:
    """Inject registered TwinStateService and count REST invocations."""
    twin = cast(TwinStateService, request.app.state.twin_service)
    twin.record_request()
    return twin


def get_stream_hub(request: Request) -> StreamHubService:
    """Inject registered StreamHubService managing WebSocket sessions."""
    return cast(StreamHubService, request.app.state.stream_hub)


def get_sync_manager(request: Request) -> SynchronizationManagerService:
    """Inject registered SynchronizationManagerService."""
    return cast(SynchronizationManagerService, request.app.state.sync_manager)


def get_qnx_bridge(request: Request) -> QnxGatewayBridgeService:
    """Inject registered QnxGatewayBridgeService."""
    return cast(QnxGatewayBridgeService, request.app.state.qnx_bridge)


def get_config_service(request: Request) -> ConfigurationService:
    """Inject registered ConfigurationService."""
    return cast(ConfigurationService, request.app.state.config_service)


def get_monitoring_service(request: Request) -> MonitoringService:
    """Inject registered MonitoringService."""
    return cast(MonitoringService, request.app.state.monitoring_service)


def get_request_id() -> str:
    """Return active correlation request identifier."""
    return request_id_ctx.get()
