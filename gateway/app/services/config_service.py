"""Managed ConfigurationService supporting profiles, feature flags & atomic runtime reload."""

from __future__ import annotations

from pathlib import Path

from pydantic import BaseModel

from app.core.config import EnvironmentProfile, GatewaySettings
from app.core.config_manager import (
    CentralizedGatewayConfig,
    FeatureFlags,
    FeatureFlagsPatch,
    load_centralized_config,
)
from app.core.errors import ConfigurationError
from app.core.logging import get_logger
from app.schemas.domain import GatewayRuntimeConfigUpdate
from app.schemas.system import ServiceHealthItem, ServiceState
from app.services.simulation_store import TwinStateService

_LOGGER = get_logger("services.config")


class ConfigReloadRequest(BaseModel):
    profile: EnvironmentProfile | None = None
    configFile: str | None = None


class ConfigReloadStatus(BaseModel):
    reloaded: bool
    profile: EnvironmentProfile
    version: int
    reloadCount: int
    sourcesApplied: list[str]
    config: CentralizedGatewayConfig


class ConfigurationService:
    """Centralized configuration manager with atomic reload & runtime propagation."""

    def __init__(
        self,
        *,
        settings: GatewaySettings,
        twin_service: TwinStateService,
        config_dir: Path | None = None,
    ) -> None:
        self._settings = settings
        self._twin = twin_service
        self._config_dir = config_dir
        self._state: ServiceState = "registered"
        self._version = 1
        self._reload_count = 0
        self._last_error: str | None = None
        self._config = load_centralized_config(
            settings=settings,
            config_dir=config_dir,
            version=self._version,
        )

    @property
    def service_name(self) -> str:
        return "configuration"

    @property
    def is_critical(self) -> bool:
        return True

    async def start(self) -> None:
        self._apply_runtime_settings(self._config)
        self._state = "running"

    async def stop(self) -> None:
        self._state = "stopped"

    def health_status(self) -> ServiceHealthItem:
        return ServiceHealthItem(
            name=self.service_name,
            state=self._state,
            critical=self.is_critical,
            detail=(
                f"profile={self._config.profile} v{self._config.version}, "
                f"reloads={self._reload_count}"
            ),
        )

    def _apply_runtime_settings(self, cfg: CentralizedGatewayConfig) -> None:
        self._twin.update_configuration(
            GatewayRuntimeConfigUpdate(
                siteName=cfg.telemetry.site_name,
                telemetryRateHz=cfg.telemetry.telemetry_rate_hz,
            )
        )

    def get_full_config(self) -> CentralizedGatewayConfig:
        return self._config

    def get_feature_flags(self) -> FeatureFlags:
        return self._config.features

    def update_feature_flags(self, patch: FeatureFlagsPatch) -> FeatureFlags:
        updates = patch.model_dump(exclude_none=True)
        updated_flags = self._config.features.model_copy(update=updates)
        self._version += 1
        self._config = self._config.model_copy(
            update={"features": updated_flags, "version": self._version}
        )
        return updated_flags

    def reload(
        self,
        *,
        profile: EnvironmentProfile | None = None,
        config_file: str | None = None,
    ) -> ConfigReloadStatus:
        """Atomically reload JSON/YAML/Env configuration; keeps old config intact on error."""
        explicit = Path(config_file) if config_file else None
        next_version = self._version + 1
        try:
            candidate = load_centralized_config(
                settings=self._settings,
                profile=profile or self._config.profile,
                config_dir=self._config_dir,
                explicit_file=explicit,
                version=next_version,
            )
        except ConfigurationError as exc:
            self._last_error = str(exc)
            _LOGGER.warning("Rejected invalid configuration reload: %s", exc)
            raise

        self._version = next_version
        self._reload_count += 1
        self._last_error = None
        self._config = candidate
        self._apply_runtime_settings(candidate)
        _LOGGER.info(
            "Reloaded gateway config: profile=%s version=%s sources=%s",
            candidate.profile,
            candidate.version,
            candidate.sources_applied,
        )
        return ConfigReloadStatus(
            reloaded=True,
            profile=candidate.profile,
            version=candidate.version,
            reloadCount=self._reload_count,
            sourcesApplied=list(candidate.sources_applied),
            config=candidate,
        )

    def switch_profile(self, profile: EnvironmentProfile) -> ConfigReloadStatus:
        """Switch active environment profile and atomically apply matching file."""
        return self.reload(profile=profile)
