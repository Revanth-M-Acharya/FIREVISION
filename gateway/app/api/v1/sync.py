"""Synchronization REST endpoints: IDs, versions, diffs, clock skew & consistency."""

from __future__ import annotations

from fastapi import APIRouter, Depends, Query

from app.api.v1._helpers import COMMON_ERROR_RESPONSES, ok_response
from app.dependencies.container import get_request_id, get_sync_manager
from app.schemas.common import ApiResponse
from app.schemas.sync import (
    ClockSyncResponse,
    ConflictCheckRequest,
    ConflictResolutionResult,
    ConsistencyReport,
    SnapshotDeltaPacket,
    SyncStateSummary,
    SyncVersionVector,
)
from app.services.sync_manager import SynchronizationManagerService

sync_router = APIRouter(prefix="/sync", tags=["Synchronization"])


@sync_router.get(
    "/status",
    response_model=ApiResponse[SyncStateSummary],
    responses=COMMON_ERROR_RESPONSES,
    summary="Synchronization Engine Telemetry & SSOT Status",
)
async def get_sync_status(
    sync_mgr: SynchronizationManagerService = Depends(get_sync_manager),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[SyncStateSummary]:
    return ok_response(sync_mgr.get_summary(), request_id)


@sync_router.get(
    "/version",
    response_model=ApiResponse[SyncVersionVector],
    responses=COMMON_ERROR_RESPONSES,
    summary="Authoritative Snapshot ID & Version Vector",
)
async def get_sync_version(
    sync_mgr: SynchronizationManagerService = Depends(get_sync_manager),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[SyncVersionVector]:
    return ok_response(sync_mgr.get_version_vector(), request_id)


@sync_router.get(
    "/delta",
    response_model=ApiResponse[SnapshotDeltaPacket],
    responses=COMMON_ERROR_RESPONSES,
    summary="Compute Minimal Domain Delta Between Snapshots",
)
async def get_snapshot_delta(
    from_tick: int = Query(ge=0, description="Client baseline tick."),
    to_tick: int | None = Query(default=None, ge=0, description="Target tick (defaults latest)."),
    sync_mgr: SynchronizationManagerService = Depends(get_sync_manager),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[SnapshotDeltaPacket]:
    return ok_response(sync_mgr.compute_delta(from_tick=from_tick, to_tick=to_tick), request_id)


@sync_router.get(
    "/clock",
    response_model=ApiResponse[ClockSyncResponse],
    responses=COMMON_ERROR_RESPONSES,
    summary="UTC & Replay Clock Synchronization",
)
async def get_clock_sync(
    client_ms: int | None = Query(default=None, ge=0, description="Client epoch ms."),
    sync_mgr: SynchronizationManagerService = Depends(get_sync_manager),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[ClockSyncResponse]:
    return ok_response(sync_mgr.sync_clock(client_send_ms=client_ms), request_id)


@sync_router.get(
    "/validate",
    response_model=ApiResponse[ConsistencyReport],
    responses=COMMON_ERROR_RESPONSES,
    summary="Run Digital Twin State Consistency Validation",
)
async def validate_sync_consistency(
    tick: int | None = Query(default=None, ge=0),
    sync_mgr: SynchronizationManagerService = Depends(get_sync_manager),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[ConsistencyReport]:
    return ok_response(sync_mgr.validate_consistency(tick=tick), request_id)


@sync_router.post(
    "/reconcile",
    response_model=ApiResponse[ConflictResolutionResult],
    responses=COMMON_ERROR_RESPONSES,
    summary="Detect Version Conflicts & Reconcile Divergent Client State",
)
async def reconcile_client_state(
    req: ConflictCheckRequest,
    sync_mgr: SynchronizationManagerService = Depends(get_sync_manager),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[ConflictResolutionResult]:
    return ok_response(sync_mgr.resolve_conflict(req), request_id)
