"""Replay state, playback control, and Black Box bookmark REST endpoints."""

from __future__ import annotations

from fastapi import APIRouter, Depends, status

from app.api.v1._helpers import COMMON_ERROR_RESPONSES, ok_response
from app.dependencies.container import get_request_id, get_stream_hub, get_twin_service
from app.schemas.common import ApiResponse
from app.schemas.domain import (
    BlackBoxBookmark,
    BookmarkCreateRequest,
    ReplayControlRequest,
    ReplayState,
)
from app.services.simulation_store import TwinStateService
from app.services.ws_manager import StreamHubService

replay_router = APIRouter(prefix="/replay", tags=["Replay"])


@replay_router.get(
    "",
    response_model=ApiResponse[ReplayState],
    responses=COMMON_ERROR_RESPONSES,
    summary="Get Replay Playback Status",
)
async def get_replay_status(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[ReplayState]:
    return ok_response(twin.get_replay_state(), request_id)


@replay_router.post(
    "/control",
    response_model=ApiResponse[ReplayState],
    responses=COMMON_ERROR_RESPONSES,
    summary="Control Replay Playback (play, pause, seek, step, reset, set_speed)",
)
async def control_replay(
    req: ReplayControlRequest,
    twin: TwinStateService = Depends(get_twin_service),
    hub: StreamHubService = Depends(get_stream_hub),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[ReplayState]:
    state = twin.apply_replay_control(req)
    await hub.broadcast_all_topics()
    return ok_response(state, request_id)


@replay_router.get(
    "/bookmarks",
    response_model=ApiResponse[list[BlackBoxBookmark]],
    responses=COMMON_ERROR_RESPONSES,
    summary="List Black Box Timeline Bookmarks",
)
async def list_bookmarks(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[BlackBoxBookmark]]:
    return ok_response(twin.list_bookmarks(), request_id)


@replay_router.post(
    "/bookmarks",
    status_code=status.HTTP_201_CREATED,
    response_model=ApiResponse[BlackBoxBookmark],
    responses=COMMON_ERROR_RESPONSES,
    summary="Create Black Box Timeline Bookmark",
)
async def create_bookmark(
    req: BookmarkCreateRequest,
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[BlackBoxBookmark]:
    return ok_response(twin.add_bookmark(req), request_id)
