"""System endpoints: health, readiness, version, and project metadata."""

from __future__ import annotations

from datetime import UTC, datetime

from fastapi import APIRouter, Depends, status
from fastapi.responses import JSONResponse

from app.core.config import GatewaySettings
from app.core.metadata import ProjectMetadata
from app.dependencies.container import (
    get_health_service,
    get_metadata,
    get_registry,
    get_request_id,
    get_settings,
)
from app.schemas.common import ApiResponse, ErrorEnvelope
from app.schemas.system import (
    HealthResponse,
    ProjectMetadataResponse,
    ReadinessResponse,
    VersionResponse,
)
from app.services.base import ServiceRegistry
from app.services.health_service import HealthService

system_router = APIRouter(tags=["System"])

_COMMON_ERROR_RESPONSES: dict[int | str, dict[str, object]] = {
    422: {"model": ErrorEnvelope, "description": "Request validation error"},
    500: {"model": ErrorEnvelope, "description": "Internal gateway error"},
    503: {"model": ErrorEnvelope, "description": "Service unavailable"},
}


@system_router.get(
    "/health",
    response_model=ApiResponse[HealthResponse],
    responses=_COMMON_ERROR_RESPONSES,
    summary="Gateway Liveness & Service Health",
    description=(
        "Returns process liveness, uptime, and status of all registered lifecycle services."
    ),
)
async def health_check(
    health_service: HealthService = Depends(get_health_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[HealthResponse]:
    """Return strongly typed liveness report."""
    payload = health_service.get_health()
    return ApiResponse(
        ok=payload.status == "healthy",
        data=payload,
        request_id=request_id,
        timestamp_utc=datetime.now(tz=UTC),
    )


@system_router.get(
    "/ready",
    response_model=ApiResponse[ReadinessResponse],
    responses=_COMMON_ERROR_RESPONSES,
    summary="Gateway Readiness Probe",
    description="Evaluates whether all critical registered gateway services are running.",
)
async def readiness_check(
    health_service: HealthService = Depends(get_health_service),
    request_id: str = Depends(get_request_id),
) -> JSONResponse:
    """Return 200 when ready, or 503 when critical services are not running."""
    payload = health_service.get_readiness()
    envelope: ApiResponse[ReadinessResponse] = ApiResponse(
        ok=payload.ready,
        data=payload,
        request_id=request_id,
        timestamp_utc=datetime.now(tz=UTC),
    )
    return JSONResponse(
        status_code=status.HTTP_200_OK if payload.ready else status.HTTP_503_SERVICE_UNAVAILABLE,
        content=envelope.model_dump(mode="json"),
    )


@system_router.get(
    "/version",
    response_model=ApiResponse[VersionResponse],
    responses=_COMMON_ERROR_RESPONSES,
    summary="Gateway & API Version",
    description=(
        "Returns FireVision Gateway, OpenAPI schema, Python, FastAPI, and Pydantic versions."
    ),
)
async def version_info(
    settings: GatewaySettings = Depends(get_settings),
    metadata: ProjectMetadata = Depends(get_metadata),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[VersionResponse]:
    """Return version compatibility descriptor."""
    payload = VersionResponse(
        service=metadata.service_id,
        version=metadata.version,
        api_version=metadata.api_version,
        api_prefix=settings.api_v1_prefix,
        snapshot_schema_version=metadata.snapshot_schema_version,
        python_version=metadata.python_version,
        fastapi_version=metadata.fastapi_version,
        pydantic_version=metadata.pydantic_version,
        platform=metadata.platform_summary,
    )
    return ApiResponse(
        ok=True,
        data=payload,
        request_id=request_id,
        timestamp_utc=datetime.now(tz=UTC),
    )


@system_router.get(
    "/metadata",
    response_model=ApiResponse[ProjectMetadataResponse],
    responses=_COMMON_ERROR_RESPONSES,
    summary="Project & Architecture Metadata",
    description="Exposes gateway role boundaries, site ID, OpenAPI URLs, and registered services.",
)
async def project_metadata(
    settings: GatewaySettings = Depends(get_settings),
    metadata: ProjectMetadata = Depends(get_metadata),
    registry: ServiceRegistry = Depends(get_registry),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[ProjectMetadataResponse]:
    """Return architectural metadata and active registered service names."""
    payload = ProjectMetadataResponse(
        name=metadata.name,
        service_id=metadata.service_id,
        version=metadata.version,
        architecture_role=metadata.architecture_role,
        site_name=settings.site_name,
        environment=settings.env,
        docs_enabled=settings.docs_enabled,
        openapi_url="/openapi.json" if settings.docs_enabled else None,
        docs_url="/docs" if settings.docs_enabled else None,
        redoc_url="/redoc" if settings.docs_enabled else None,
        description=metadata.description,
        registered_services=registry.list_names(),
    )
    return ApiResponse(
        ok=True,
        data=payload,
        request_id=request_id,
        timestamp_utc=datetime.now(tz=UTC),
    )
