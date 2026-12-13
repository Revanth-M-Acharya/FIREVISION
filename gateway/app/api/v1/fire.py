"""Fire & hazard REST endpoints (fires, heat cells, smoke plumes, gas clouds)."""

from __future__ import annotations

from fastapi import APIRouter, Depends

from app.api.v1._helpers import COMMON_ERROR_RESPONSES, ok_response
from app.dependencies.container import get_request_id, get_twin_service
from app.schemas.common import ApiResponse
from app.schemas.domain import (
    FireHazardCell,
    GasCloud,
    HazardAggregateResponse,
    HeatCell,
    SmokePlume,
)
from app.services.simulation_store import TwinStateService

fire_router = APIRouter(prefix="/fire", tags=["Fire & Hazards"])


@fire_router.get(
    "",
    response_model=ApiResponse[HazardAggregateResponse],
    responses=COMMON_ERROR_RESPONSES,
    summary="Get Active Fire & Hazard Aggregate",
)
async def get_hazards(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[HazardAggregateResponse]:
    return ok_response(twin.get_hazards(), request_id)


@fire_router.get(
    "/heat-cells",
    response_model=ApiResponse[list[HeatCell]],
    responses=COMMON_ERROR_RESPONSES,
    summary="List Thermal Heat Cells",
)
async def list_heat_cells(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[HeatCell]]:
    return ok_response(twin.latest_snapshot().heatCells, request_id)


@fire_router.get(
    "/smoke",
    response_model=ApiResponse[list[SmokePlume]],
    responses=COMMON_ERROR_RESPONSES,
    summary="List Volumetric Smoke Plumes",
)
async def list_smoke_plumes(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[SmokePlume]]:
    return ok_response(twin.latest_snapshot().smoke, request_id)


@fire_router.get(
    "/gas",
    response_model=ApiResponse[list[GasCloud]],
    responses=COMMON_ERROR_RESPONSES,
    summary="List Toxic CO Gas Clouds",
)
async def list_gas_clouds(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[GasCloud]]:
    return ok_response(twin.latest_snapshot().gasClouds, request_id)


@fire_router.get(
    "/{fire_id}",
    response_model=ApiResponse[FireHazardCell],
    responses=COMMON_ERROR_RESPONSES,
    summary="Get Fire Cell by ID",
)
async def get_fire_cell(
    fire_id: int,
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[FireHazardCell]:
    return ok_response(twin.get_fire(fire_id), request_id)
