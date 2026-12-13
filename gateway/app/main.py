"""FastAPI application factory and ASGI entrypoint for FireVision Gateway."""

from __future__ import annotations

import time
import uuid
from collections.abc import Awaitable, Callable

from fastapi import FastAPI, Request, Response
from fastapi.middleware.cors import CORSMiddleware

from app.api.router import build_root_router
from app.core.config import GatewaySettings, load_settings
from app.core.errors import register_exception_handlers
from app.core.lifecycle import gateway_lifespan
from app.core.logging import configure_logging, request_id_ctx
from app.core.metadata import OPENAPI_TAGS_METADATA, ProjectMetadata
from app.services.base import ServiceRegistry
from app.services.config_service import ConfigurationService
from app.services.health_service import HealthService
from app.services.monitoring_service import MonitoringService
from app.services.qnx_bridge import QnxGatewayBridgeService
from app.services.simulation_store import TwinStateService
from app.services.sync_manager import SynchronizationManagerService
from app.services.ws_manager import StreamHubService


def create_app(settings: GatewaySettings | None = None) -> FastAPI:
    """Create and wire a configured FireVision FastAPI application instance."""
    resolved_settings = settings or load_settings()
    metadata = ProjectMetadata()

    configure_logging(resolved_settings, service_id=metadata.service_id)

    registry = ServiceRegistry()
    twin_service = TwinStateService(settings=resolved_settings)
    config_service = ConfigurationService(
        settings=resolved_settings,
        twin_service=twin_service,
    )
    sync_manager = SynchronizationManagerService(twin_service=twin_service)
    stream_hub = StreamHubService(twin_service=twin_service, sync_manager=sync_manager)
    qnx_bridge = QnxGatewayBridgeService(
        settings=resolved_settings,
        twin_service=twin_service,
        stream_hub=stream_hub,
    )
    monitoring_service = MonitoringService(
        settings=resolved_settings,
        registry=registry,
        stream_hub=stream_hub,
        config_service=config_service,
    )
    stream_hub.set_timing_callback(monitoring_service.record_ws_timing)
    health_service = HealthService(
        settings=resolved_settings,
        metadata=metadata,
        registry=registry,
    )
    registry.register(twin_service)
    registry.register(config_service)
    registry.register(sync_manager)
    registry.register(stream_hub)
    registry.register(qnx_bridge)
    registry.register(monitoring_service)
    registry.register(health_service)

    app = FastAPI(
        title=metadata.name,
        version=metadata.version,
        description=metadata.description,
        debug=resolved_settings.debug,
        openapi_tags=OPENAPI_TAGS_METADATA,
        openapi_url="/openapi.json" if resolved_settings.docs_enabled else None,
        docs_url="/docs" if resolved_settings.docs_enabled else None,
        redoc_url="/redoc" if resolved_settings.docs_enabled else None,
        license_info={"name": metadata.license_name},
        lifespan=gateway_lifespan,
    )

    app.state.settings = resolved_settings
    app.state.metadata = metadata
    app.state.registry = registry
    app.state.twin_service = twin_service
    app.state.config_service = config_service
    app.state.sync_manager = sync_manager
    app.state.stream_hub = stream_hub
    app.state.qnx_bridge = qnx_bridge
    app.state.monitoring_service = monitoring_service
    app.state.health_service = health_service

    app.add_middleware(
        CORSMiddleware,
        allow_origins=resolved_settings.cors_origins,
        allow_credentials=True,
        allow_methods=["*"],
        allow_headers=["*"],
    )

    @app.middleware("http")
    async def attach_request_id(
        request: Request,
        call_next: Callable[[Request], Awaitable[Response]],
    ) -> Response:
        req_id = request.headers.get("X-Request-ID") or uuid.uuid4().hex
        token = request_id_ctx.set(req_id)
        t0 = time.perf_counter()
        status_code = 500
        try:
            response = await call_next(request)
            status_code = response.status_code
        finally:
            elapsed_ms = (time.perf_counter() - t0) * 1000.0
            monitoring_service.record_api_timing(
                path=request.url.path,
                status_code=status_code,
                duration_ms=elapsed_ms,
            )
            request_id_ctx.reset(token)
        response.headers["X-Request-ID"] = req_id
        response.headers["X-Process-Time-Ms"] = f"{elapsed_ms:.3f}"
        return response

    register_exception_handlers(app)
    app.include_router(build_root_router(resolved_settings))
    return app


app = create_app()
