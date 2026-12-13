"""Industrial Robots & Autonomous AGV REST endpoints."""

from __future__ import annotations

from fastapi import APIRouter, Depends, Query

from app.api.v1._helpers import COMMON_ERROR_RESPONSES, ok_response
from app.dependencies.container import get_request_id, get_stream_hub, get_twin_service
from app.schemas.common import ApiResponse
from app.schemas.domain import RobotState, RobotStateUpdateRequest
from app.services.simulation_store import TwinStateService
from app.services.ws_manager import StreamHubService

robots_router = APIRouter(prefix="/robots", tags=["Robots"])


@robots_router.get(
    "",
    response_model=ApiResponse[list[RobotState]],
    responses=COMMON_ERROR_RESPONSES,
    summary="List Industrial Robots & AGVs",
)
async def list_robots(
    floor_id: int | None = Query(default=None, ge=1),
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[RobotState]]:
    return ok_response(twin.list_robots(floor_id=floor_id), request_id)


@robots_router.get(
    "/{robot_id}",
    response_model=ApiResponse[RobotState],
    responses=COMMON_ERROR_RESPONSES,
    summary="Get Robot / AGV by ID",
)
async def get_robot(
    robot_id: int,
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[RobotState]:
    return ok_response(twin.get_robot(robot_id), request_id)


@robots_router.patch(
    "/{robot_id}",
    response_model=ApiResponse[RobotState],
    responses=COMMON_ERROR_RESPONSES,
    summary="Update Robot Visualization / E-Stop State",
)
async def update_robot(
    robot_id: int,
    patch: RobotStateUpdateRequest,
    twin: TwinStateService = Depends(get_twin_service),
    hub: StreamHubService = Depends(get_stream_hub),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[RobotState]:
    updated = twin.update_robot(robot_id, patch)
    await hub.publish_topic(
        "robot",
        [r.model_dump(mode="json") for r in twin.list_robots()],
        tick=twin.latest_snapshot().tick,
    )
    return ok_response(updated, request_id)
