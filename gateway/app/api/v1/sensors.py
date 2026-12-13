"""Sensor telemetry REST endpoints."""

from __future__ import annotations

from fastapi import APIRouter, Depends, Query

from app.api.v1._helpers import COMMON_ERROR_RESPONSES, ok_response
from app.dependencies.container import get_request_id, get_twin_service
from app.schemas.common import ApiResponse
from app.schemas.domain import SensorHealth, SensorKind, SensorState
from app.services.simulation_store import TwinStateService

sensors_router = APIRouter(prefix="/sensors", tags=["Sensors"])


@sensors_router.get(
    "",
    response_model=ApiResponse[list[SensorState]],
    responses=COMMON_ERROR_RESPONSES,
    summary="List Active Sensors",
)
async def list_sensors(
    floor_id: int | None = Query(default=None, ge=1),
    kind: SensorKind | None = Query(default=None),
    health: SensorHealth | None = Query(default=None),
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[SensorState]]:
    return ok_response(
        twin.list_sensors(floor_id=floor_id, kind=kind, health=health),
        request_id,
    )


@sensors_router.get(
    "/{sensor_id}",
    response_model=ApiResponse[SensorState],
    responses=COMMON_ERROR_RESPONSES,
    summary="Get Sensor by ID",
)
async def get_sensor(
    sensor_id: int,
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[SensorState]:
    return ok_response(twin.get_sensor(sensor_id), request_id)
