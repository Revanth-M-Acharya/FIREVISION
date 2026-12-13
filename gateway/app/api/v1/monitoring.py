"""Application monitoring, diagnostics, logs, FPS ingestion & health dashboard backend."""

from __future__ import annotations

from fastapi import APIRouter, Depends, Query

from app.api.v1._helpers import COMMON_ERROR_RESPONSES, ok_response
from app.dependencies.container import get_monitoring_service, get_request_id
from app.schemas.common import ApiResponse
from app.schemas.monitoring import (
    ApplicationLogRecord,
    DiagnosticsResponse,
    FpsReportRequest,
    FpsTelemetrySummary,
    MonitoringDashboardResponse,
    PerformanceCountersResponse,
    SystemResourcesSnapshot,
)
from app.services.monitoring_service import MonitoringService

monitoring_router = APIRouter(prefix="/monitoring", tags=["Monitoring"])


@monitoring_router.get(
    "/dashboard",
    response_model=ApiResponse[MonitoringDashboardResponse],
    responses=COMMON_ERROR_RESPONSES,
    summary="Unified Health Dashboard Backend Summary",
)
async def get_monitoring_dashboard(
    mon: MonitoringService = Depends(get_monitoring_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[MonitoringDashboardResponse]:
    return ok_response(mon.get_dashboard(), request_id)


@monitoring_router.get(
    "/counters",
    response_model=ApiResponse[PerformanceCountersResponse],
    responses=COMMON_ERROR_RESPONSES,
    summary="API, WebSocket & FPS Latency Counters",
)
async def get_performance_counters(
    mon: MonitoringService = Depends(get_monitoring_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[PerformanceCountersResponse]:
    return ok_response(mon.get_counters(), request_id)


@monitoring_router.get(
    "/resources",
    response_model=ApiResponse[SystemResourcesSnapshot],
    responses=COMMON_ERROR_RESPONSES,
    summary="Process Memory (RSS), CPU & Thread Telemetry",
)
async def get_system_resources(
    mon: MonitoringService = Depends(get_monitoring_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[SystemResourcesSnapshot]:
    return ok_response(mon.collect_resources(), request_id)


@monitoring_router.get(
    "/diagnostics",
    response_model=ApiResponse[DiagnosticsResponse],
    responses=COMMON_ERROR_RESPONSES,
    summary="Subsystem Diagnostics & Health Verification",
)
async def get_diagnostics(
    mon: MonitoringService = Depends(get_monitoring_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[DiagnosticsResponse]:
    return ok_response(mon.run_diagnostics(), request_id)


@monitoring_router.get(
    "/logs",
    response_model=ApiResponse[list[ApplicationLogRecord]],
    responses=COMMON_ERROR_RESPONSES,
    summary="Query Structured Application Logs",
)
async def get_application_logs(
    level: str | None = Query(default=None, description="Optional level filter (INFO, WARNING)."),
    limit: int = Query(default=50, ge=1, le=250),
    mon: MonitoringService = Depends(get_monitoring_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[ApplicationLogRecord]]:
    return ok_response(mon.list_logs(level=level, limit=limit), request_id)


@monitoring_router.post(
    "/fps",
    response_model=ApiResponse[FpsTelemetrySummary],
    responses=COMMON_ERROR_RESPONSES,
    summary="Report Client Rendering FPS & Frame Time Telemetry",
)
async def report_fps_telemetry(
    req: FpsReportRequest,
    mon: MonitoringService = Depends(get_monitoring_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[FpsTelemetrySummary]:
    return ok_response(mon.record_fps(req), request_id)
