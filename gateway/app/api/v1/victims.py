"""Victims / occupants triage REST endpoints."""

from __future__ import annotations

from fastapi import APIRouter, Depends, Query

from app.api.v1._helpers import COMMON_ERROR_RESPONSES, ok_response
from app.dependencies.container import get_request_id, get_twin_service
from app.schemas.common import ApiResponse
from app.schemas.domain import OccupantState, VictimBucket
from app.services.simulation_store import TwinStateService

victims_router = APIRouter(prefix="/victims", tags=["Victims"])


@victims_router.get(
    "",
    response_model=ApiResponse[list[OccupantState]],
    responses=COMMON_ERROR_RESPONSES,
    summary="List Occupants & Triaged Victims",
)
async def list_victims(
    floor_id: int | None = Query(default=None, ge=1),
    bucket: VictimBucket | None = Query(default=None),
    trapped: bool | None = Query(default=None),
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[OccupantState]]:
    return ok_response(
        twin.list_victims(floor_id=floor_id, bucket=bucket, trapped=trapped),
        request_id,
    )


@victims_router.get(
    "/{victim_id}",
    response_model=ApiResponse[OccupantState],
    responses=COMMON_ERROR_RESPONSES,
    summary="Get Victim / Occupant by ID",
)
async def get_victim(
    victim_id: int,
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[OccupantState]:
    return ok_response(twin.get_victim(victim_id), request_id)
