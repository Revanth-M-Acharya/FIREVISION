"""Simulation execution status and stepping REST endpoints."""

from __future__ import annotations

from fastapi import APIRouter, Depends

from app.api.v1._helpers import COMMON_ERROR_RESPONSES, ok_response
from app.dependencies.container import get_request_id, get_twin_service
from app.schemas.common import ApiResponse
from app.schemas.domain import (
    SimulationControlStatus,
    SimulationModeRequest,
    SimulationStepRequest,
)
from app.services.simulation_store import TwinStateService

simulation_router = APIRouter(prefix="/simulation", tags=["Simulation"])


@simulation_router.get(
    "",
    response_model=ApiResponse[SimulationControlStatus],
    responses=COMMON_ERROR_RESPONSES,
    summary="Get Simulation Engine Control Status",
)
async def get_simulation_status(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[SimulationControlStatus]:
    return ok_response(twin.get_simulation_status(), request_id)


@simulation_router.post(
    "/step",
    response_model=ApiResponse[SimulationControlStatus],
    responses=COMMON_ERROR_RESPONSES,
    summary="Advance Simulation by N Ticks",
)
async def step_simulation(
    req: SimulationStepRequest,
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[SimulationControlStatus]:
    return ok_response(twin.step_simulation(req.steps), request_id)


@simulation_router.post(
    "/reset",
    response_model=ApiResponse[SimulationControlStatus],
    responses=COMMON_ERROR_RESPONSES,
    summary="Reset Simulation to Tick 0",
)
async def reset_simulation(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[SimulationControlStatus]:
    return ok_response(twin.reset_simulation(), request_id)


@simulation_router.post(
    "/mode",
    response_model=ApiResponse[SimulationControlStatus],
    responses=COMMON_ERROR_RESPONSES,
    summary="Configure Simulation Running State & Tick Rate",
)
async def configure_simulation_mode(
    req: SimulationModeRequest,
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[SimulationControlStatus]:
    return ok_response(
        twin.set_simulation_mode(running=req.running, tick_rate_hz=req.tickRateHz),
        request_id,
    )
