"""Snapshot endpoints including direct Digital Twin adapter compatibility."""

from __future__ import annotations

from fastapi import APIRouter, Depends, Query

from app.api.v1._helpers import COMMON_ERROR_RESPONSES, ok_response
from app.dependencies.container import get_request_id, get_twin_service
from app.schemas.common import ApiResponse
from app.schemas.domain import DigitalTwinSnapshot
from app.services.simulation_store import TwinStateService

snapshots_router = APIRouter(tags=["Snapshots"])


@snapshots_router.get(
    "/snapshot/latest",
    response_model=DigitalTwinSnapshot,
    responses=COMMON_ERROR_RESPONSES,
    summary="Latest Canonical Digital Twin Snapshot (Direct Contract)",
    description=(
        "Unwrapped DigitalTwinSnapshot contract consumed by FastApiSnapshotAdapter "
        "including canonical FNV-1a integrity digest."
    ),
)
async def get_canonical_latest_snapshot(
    twin: TwinStateService = Depends(get_twin_service),
) -> DigitalTwinSnapshot:
    return twin.latest_snapshot()


@snapshots_router.get(
    "/snapshots",
    response_model=ApiResponse[list[DigitalTwinSnapshot]],
    responses=COMMON_ERROR_RESPONSES,
    summary="List Archived Snapshots",
)
async def list_snapshots(
    offset: int = Query(default=0, ge=0),
    limit: int = Query(default=10, ge=1, le=50),
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[DigitalTwinSnapshot]]:
    return ok_response(twin.list_snapshots(offset=offset, limit=limit), request_id)


@snapshots_router.get(
    "/snapshots/latest",
    response_model=ApiResponse[DigitalTwinSnapshot],
    responses=COMMON_ERROR_RESPONSES,
    summary="Latest Enveloped Digital Twin Snapshot",
)
async def get_enveloped_latest_snapshot(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[DigitalTwinSnapshot]:
    return ok_response(twin.latest_snapshot(), request_id)


@snapshots_router.get(
    "/snapshots/{tick}",
    response_model=ApiResponse[DigitalTwinSnapshot],
    responses=COMMON_ERROR_RESPONSES,
    summary="Get Snapshot by Simulation Tick",
)
async def get_snapshot_by_tick(
    tick: int,
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[DigitalTwinSnapshot]:
    return ok_response(twin.snapshot_by_tick(tick), request_id)
