"""Firefighter responder telemetry REST endpoints."""

from __future__ import annotations

from fastapi import APIRouter, Depends, Query

from app.api.v1._helpers import COMMON_ERROR_RESPONSES, ok_response
from app.dependencies.container import get_request_id, get_twin_service
from app.schemas.common import ApiResponse
from app.schemas.domain import FirefighterState, FirefighterStateKind
from app.services.simulation_store import TwinStateService

firefighters_router = APIRouter(prefix="/firefighters", tags=["Firefighters"])


@firefighters_router.get(
    "",
    response_model=ApiResponse[list[FirefighterState]],
    responses=COMMON_ERROR_RESPONSES,
    summary="List Active Firefighters",
)
async def list_firefighters(
    floor_id: int | None = Query(default=None, ge=1),
    state: FirefighterStateKind | None = Query(default=None),
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[FirefighterState]]:
    return ok_response(twin.list_firefighters(floor_id=floor_id, state=state), request_id)


@firefighters_router.get(
    "/{firefighter_id}",
    response_model=ApiResponse[FirefighterState],
    responses=COMMON_ERROR_RESPONSES,
    summary="Get Firefighter by ID",
)
async def get_firefighter(
    firefighter_id: int,
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[FirefighterState]:
    return ok_response(twin.get_firefighter(firefighter_id), request_id)
