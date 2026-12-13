"""Gateway runtime configuration inspection & safe non-secret updates."""

from __future__ import annotations

from fastapi import APIRouter, Depends

from app.api.v1._helpers import COMMON_ERROR_RESPONSES, ok_response
from app.dependencies.container import get_request_id, get_twin_service
from app.schemas.common import ApiResponse
from app.schemas.domain import GatewayRuntimeConfigResponse, GatewayRuntimeConfigUpdate
from app.services.simulation_store import TwinStateService

configuration_router = APIRouter(prefix="/configuration", tags=["Configuration"])


@configuration_router.get(
    "",
    response_model=ApiResponse[GatewayRuntimeConfigResponse],
    responses=COMMON_ERROR_RESPONSES,
    summary="Get Active Gateway Runtime Configuration",
)
async def get_configuration(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[GatewayRuntimeConfigResponse]:
    return ok_response(twin.get_configuration(), request_id)


@configuration_router.patch(
    "",
    response_model=ApiResponse[GatewayRuntimeConfigResponse],
    responses=COMMON_ERROR_RESPONSES,
    summary="Update Non-Secret Runtime Visualization Configuration",
)
async def update_configuration(
    patch: GatewayRuntimeConfigUpdate,
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[GatewayRuntimeConfigResponse]:
    return ok_response(twin.update_configuration(patch), request_id)
