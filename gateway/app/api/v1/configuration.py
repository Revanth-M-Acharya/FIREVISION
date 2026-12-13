"""Gateway configuration inspection, feature flags, profile switching & reload APIs."""

from __future__ import annotations

from fastapi import APIRouter, Depends

from app.api.v1._helpers import COMMON_ERROR_RESPONSES, ok_response
from app.core.config import EnvironmentProfile
from app.core.config_manager import (
    CentralizedGatewayConfig,
    FeatureFlags,
    FeatureFlagsPatch,
)
from app.dependencies.container import (
    get_config_service,
    get_request_id,
    get_twin_service,
)
from app.schemas.common import ApiResponse
from app.schemas.domain import GatewayRuntimeConfigResponse, GatewayRuntimeConfigUpdate
from app.services.config_service import (
    ConfigReloadRequest,
    ConfigReloadStatus,
    ConfigurationService,
)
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


@configuration_router.get(
    "/full",
    response_model=ApiResponse[CentralizedGatewayConfig],
    responses=COMMON_ERROR_RESPONSES,
    summary="Get Centralized JSON/YAML/Env Configuration Profile & Versioning",
)
async def get_full_configuration(
    cfg_svc: ConfigurationService = Depends(get_config_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[CentralizedGatewayConfig]:
    return ok_response(cfg_svc.get_full_config(), request_id)


@configuration_router.get(
    "/features",
    response_model=ApiResponse[FeatureFlags],
    responses=COMMON_ERROR_RESPONSES,
    summary="List Active Runtime Feature Flags",
)
async def get_feature_flags(
    cfg_svc: ConfigurationService = Depends(get_config_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[FeatureFlags]:
    return ok_response(cfg_svc.get_feature_flags(), request_id)


@configuration_router.patch(
    "/features",
    response_model=ApiResponse[FeatureFlags],
    responses=COMMON_ERROR_RESPONSES,
    summary="Toggle Runtime Feature Flags",
)
async def update_feature_flags(
    patch: FeatureFlagsPatch,
    cfg_svc: ConfigurationService = Depends(get_config_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[FeatureFlags]:
    return ok_response(cfg_svc.update_feature_flags(patch), request_id)


@configuration_router.post(
    "/reload",
    response_model=ApiResponse[ConfigReloadStatus],
    responses=COMMON_ERROR_RESPONSES,
    summary="Atomically Reload Centralized JSON/YAML/Env Configuration",
)
async def reload_configuration(
    req: ConfigReloadRequest | None = None,
    cfg_svc: ConfigurationService = Depends(get_config_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[ConfigReloadStatus]:
    target_profile = req.profile if req else None
    target_file = req.configFile if req else None
    return ok_response(
        cfg_svc.reload(profile=target_profile, config_file=target_file),
        request_id,
    )


@configuration_router.post(
    "/profile/{profile}",
    response_model=ApiResponse[ConfigReloadStatus],
    responses=COMMON_ERROR_RESPONSES,
    summary="Switch Active Deployment Profile (development | testing | staging | production)",
)
async def switch_configuration_profile(
    profile: EnvironmentProfile,
    cfg_svc: ConfigurationService = Depends(get_config_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[ConfigReloadStatus]:
    return ok_response(cfg_svc.switch_profile(profile), request_id)
