"""System status, operational statistics, and gateway metrics endpoints."""

from __future__ import annotations

from fastapi import APIRouter, Depends

from app.api.v1._helpers import COMMON_ERROR_RESPONSES, ok_response
from app.dependencies.container import get_registry, get_request_id, get_twin_service
from app.schemas.common import ApiResponse
from app.schemas.domain import (
    MetricsSnapshotResponse,
    StatisticsSummary,
    SystemStatusResponse,
)
from app.services.base import ServiceRegistry
from app.services.simulation_store import TwinStateService

telemetry_router = APIRouter(tags=["Statistics & Metrics"])


@telemetry_router.get(
    "/system/status",
    response_model=ApiResponse[SystemStatusResponse],
    responses=COMMON_ERROR_RESPONSES,
    summary="Aggregate System Operational Status",
)
async def get_system_status(
    twin: TwinStateService = Depends(get_twin_service),
    registry: ServiceRegistry = Depends(get_registry),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[SystemStatusResponse]:
    return ok_response(
        twin.get_system_status(registered_services=registry.list_names()),
        request_id,
    )


@telemetry_router.get(
    "/statistics",
    response_model=ApiResponse[StatisticsSummary],
    responses=COMMON_ERROR_RESPONSES,
    summary="Facility & Emergency Operations Statistics",
)
async def get_statistics(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[StatisticsSummary]:
    return ok_response(twin.get_statistics(), request_id)


@telemetry_router.get(
    "/metrics",
    response_model=ApiResponse[MetricsSnapshotResponse],
    responses=COMMON_ERROR_RESPONSES,
    summary="Gateway & Pipeline Performance Metrics",
)
async def get_metrics(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[MetricsSnapshotResponse]:
    return ok_response(twin.get_metrics(), request_id)
