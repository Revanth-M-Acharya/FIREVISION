"""Camera preset and viewport target REST endpoints."""

from __future__ import annotations

from fastapi import APIRouter, Depends

from app.api.v1._helpers import COMMON_ERROR_RESPONSES, ok_response
from app.dependencies.container import get_request_id, get_twin_service
from app.schemas.common import ApiResponse
from app.schemas.domain import CameraState, CameraUpdateRequest
from app.services.simulation_store import TwinStateService

camera_router = APIRouter(prefix="/camera", tags=["Camera"])


@camera_router.get(
    "",
    response_model=ApiResponse[CameraState],
    responses=COMMON_ERROR_RESPONSES,
    summary="Get Current Camera Configuration",
)
async def get_camera_state(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[CameraState]:
    return ok_response(twin.get_camera(), request_id)


@camera_router.put(
    "",
    response_model=ApiResponse[CameraState],
    responses=COMMON_ERROR_RESPONSES,
    summary="Update Camera Preset / Target",
)
async def update_camera_state(
    patch: CameraUpdateRequest,
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[CameraState]:
    return ok_response(twin.update_camera(patch), request_id)


@camera_router.post(
    "/reset",
    response_model=ApiResponse[CameraState],
    responses=COMMON_ERROR_RESPONSES,
    summary="Reset Camera to Isometric Default",
)
async def reset_camera_state(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[CameraState]:
    return ok_response(twin.reset_camera(), request_id)
