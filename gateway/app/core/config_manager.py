"""Centralized JSON/YAML/Env configuration loader with profiles and feature flags (Phase 9.7)."""

from __future__ import annotations

import json
import os
from datetime import UTC, datetime
from pathlib import Path
from typing import Literal, cast

import yaml
from pydantic import BaseModel, Field, ValidationError

from app.core.config import (
    EnvironmentProfile,
    GatewaySettings,
    LogFormat,
    LogLevel,
    QnxBridgeMode,
    QnxProtocolKind,
)
from app.core.errors import ConfigurationError

_DEFAULT_CONFIG_DIR = Path(__file__).resolve().parents[2] / "config"


class FeatureFlags(BaseModel):
    """Typed runtime feature switches governing non-safety-critical gateway behavior."""

    ws_compression: bool = True
    ws_delta_sync: bool = True
    ws_recovery_buffer: bool = True
    qnx_auto_normalize: bool = True
    strict_checksum_validation: bool = True
    enable_experimental_ai_hooks: bool = False
    enable_mock_qnx_simulation: bool = True


class FeatureFlagsPatch(BaseModel):
    """Partial update payload for runtime feature-flag toggles."""

    ws_compression: bool | None = None
    ws_delta_sync: bool | None = None
    ws_recovery_buffer: bool | None = None
    qnx_auto_normalize: bool | None = None
    strict_checksum_validation: bool | None = None
    enable_experimental_ai_hooks: bool | None = None
    enable_mock_qnx_simulation: bool | None = None


class TelemetryConfig(BaseModel):
    site_name: str = Field(default="ASTRAFORGE AMC-01", min_length=2, max_length=80)
    telemetry_rate_hz: float = Field(default=10.0, gt=0.0, le=60.0)
    max_archive_ticks: int = Field(default=40, ge=1, le=5000)


class StreamingConfig(BaseModel):
    heartbeat_interval_s: float = Field(default=5.0, gt=0.1, le=120.0)
    heartbeat_timeout_s: float = Field(default=20.0, gt=1.0, le=600.0)
    default_queue_size: int = Field(default=32, ge=2, le=512)
    compression_threshold_bytes: int = Field(default=512, ge=64, le=1_048_576)
    history_capacity: int = Field(default=256, ge=16, le=4096)


class QnxConfig(BaseModel):
    mode: QnxBridgeMode = "mock"
    protocol: QnxProtocolKind = "mock_in_memory"
    endpoint: str = Field(default="mock://qnx/dev/name/firevision_bus", min_length=1)


class CentralizedGatewayConfig(BaseModel):
    """Unified typed configuration resolved across base, profile, file, and env."""

    profile: EnvironmentProfile = "development"
    version: int = Field(default=1, ge=1)
    loaded_at_utc: datetime = Field(default_factory=lambda: datetime.now(tz=UTC))
    sources_applied: list[str] = Field(default_factory=list)

    gateway_host: str = Field(default="127.0.0.1", min_length=1)
    gateway_port: int = Field(default=8000, ge=1, le=65535)
    log_level: LogLevel = "INFO"
    log_format: LogFormat = "json"
    docs_enabled: bool = True
    debug: bool = False
    api_v1_prefix: str = "/api/v1"
    cors_origins: list[str] = Field(
        default_factory=lambda: ["http://127.0.0.1:5173", "http://localhost:5173"]
    )

    telemetry: TelemetryConfig = Field(default_factory=TelemetryConfig)
    streaming: StreamingConfig = Field(default_factory=StreamingConfig)
    qnx: QnxConfig = Field(default_factory=QnxConfig)
    features: FeatureFlags = Field(default_factory=FeatureFlags)


def deep_merge_dicts(base: dict[str, object], override: dict[str, object]) -> dict[str, object]:
    """Recursively merge nested dictionaries without mutating inputs."""
    merged: dict[str, object] = dict(base)
    for key, val in override.items():
        existing = merged.get(key)
        if isinstance(existing, dict) and isinstance(val, dict):
            merged[key] = deep_merge_dicts(
                cast(dict[str, object], existing),
                cast(dict[str, object], val),
            )
        else:
            merged[key] = val
    return merged


def _parse_structured_file(path: Path) -> dict[str, object]:
    if not path.exists():
        raise ConfigurationError(f"Configuration file not found: {path}")
    suffix = path.suffix.lower()
    raw_text = path.read_text(encoding="utf-8")
    try:
        if suffix == ".json":
            loaded = json.loads(raw_text)
        elif suffix in (".yaml", ".yml"):
            loaded = yaml.safe_load(raw_text)
        else:
            raise ConfigurationError(
                f"Unsupported config format '{suffix}' for {path} (expected .json, .yaml, or .yml)"
            )
    except (json.JSONDecodeError, yaml.YAMLError) as exc:
        raise ConfigurationError(f"Malformed config file {path}: {exc}") from exc

    if loaded is None:
        return {}
    if not isinstance(loaded, dict):
        raise ConfigurationError(f"Config root in {path} must be a mapping/object")
    return cast(dict[str, object], loaded)


def _find_profile_file(config_dir: Path, stem: str) -> Path | None:
    for ext in (".yaml", ".yml", ".json"):
        candidate = config_dir / f"{stem}{ext}"
        if candidate.exists():
            return candidate
    return None


def _read_env_overrides() -> tuple[dict[str, object], list[str]]:
    overrides: dict[str, object] = {}
    sources: list[str] = []

    simple_map: dict[str, str] = {
        "FIREVISION_GATEWAY_HOST": "gateway_host",
        "FIREVISION_GATEWAY_PORT": "gateway_port",
        "FIREVISION_LOG_LEVEL": "log_level",
        "FIREVISION_LOG_FORMAT": "log_format",
        "FIREVISION_DOCS_ENABLED": "docs_enabled",
        "FIREVISION_DEBUG": "debug",
        "FIREVISION_API_V1_PREFIX": "api_v1_prefix",
    }
    for env_key, field_name in simple_map.items():
        val = os.getenv(env_key)
        if val is not None:
            if field_name == "gateway_port":
                overrides[field_name] = int(val)
            elif field_name in ("docs_enabled", "debug"):
                overrides[field_name] = val.strip().lower() in ("1", "true", "yes", "on")
            elif field_name == "log_level":
                overrides[field_name] = val.strip().upper()
            else:
                overrides[field_name] = val
            sources.append(f"env:{env_key}")

    site = os.getenv("FIREVISION_SITE_NAME")
    rate = os.getenv("FIREVISION_TELEMETRY_RATE_HZ")
    if site is not None or rate is not None:
        tel: dict[str, object] = {}
        if site is not None:
            tel["site_name"] = site
            sources.append("env:FIREVISION_SITE_NAME")
        if rate is not None:
            tel["telemetry_rate_hz"] = float(rate)
            sources.append("env:FIREVISION_TELEMETRY_RATE_HZ")
        overrides["telemetry"] = tel

    feature_prefix = "FIREVISION_FEATURE_"
    feat_patch: dict[str, object] = {}
    for key, val in os.environ.items():
        if key.startswith(feature_prefix):
            flag_name = key[len(feature_prefix) :].lower()
            feat_patch[flag_name] = val.strip().lower() in ("1", "true", "yes", "on")
            sources.append(f"env:{key}")
    if feat_patch:
        overrides["features"] = feat_patch

    return overrides, sources


def load_centralized_config(
    *,
    settings: GatewaySettings,
    profile: EnvironmentProfile | None = None,
    config_dir: Path | None = None,
    explicit_file: Path | None = None,
    version: int = 1,
) -> CentralizedGatewayConfig:
    """Resolve config strictly: base -> profile -> explicit file -> env variables."""
    directory = config_dir or _DEFAULT_CONFIG_DIR
    target_profile: EnvironmentProfile = profile or settings.env
    merged: dict[str, object] = {
        "profile": target_profile,
        "version": version,
        "gateway_host": settings.gateway_host,
        "gateway_port": settings.gateway_port,
        "log_level": settings.log_level,
        "log_format": settings.log_format,
        "docs_enabled": settings.docs_enabled,
        "debug": settings.debug,
        "api_v1_prefix": settings.api_v1_prefix,
        "cors_origins": list(settings.cors_origins),
        "telemetry": {"site_name": settings.site_name},
        "qnx": {
            "mode": settings.qnx_mode,
            "protocol": settings.qnx_protocol,
            "endpoint": settings.qnx_endpoint,
        },
    }
    sources: list[str] = ["settings:GatewaySettings"]

    base_file = _find_profile_file(directory, "base")
    if base_file is not None:
        merged = deep_merge_dicts(merged, _parse_structured_file(base_file))
        sources.append(f"file:{base_file.name}")

    profile_file = _find_profile_file(directory, target_profile)
    if profile_file is not None:
        merged = deep_merge_dicts(merged, _parse_structured_file(profile_file))
        sources.append(f"profile:{profile_file.name}")

    env_file_str = os.getenv("FIREVISION_CONFIG_FILE")
    override_path = explicit_file or (Path(env_file_str) if env_file_str else None)
    if override_path is not None:
        merged = deep_merge_dicts(merged, _parse_structured_file(override_path))
        sources.append(f"override:{override_path.name}")

    try:
        env_overrides, env_sources = _read_env_overrides()
    except ValueError as exc:
        raise ConfigurationError(f"Invalid environment variable configuration: {exc}") from exc

    if env_overrides:
        merged = deep_merge_dicts(merged, env_overrides)
        sources.extend(env_sources)

    merged["profile"] = target_profile
    merged["version"] = version
    merged["sources_applied"] = sources
    merged["loaded_at_utc"] = datetime.now(tz=UTC)

    try:
        return CentralizedGatewayConfig.model_validate(merged)
    except ValidationError as exc:
        raise ConfigurationError(f"Configuration validation failed: {exc}") from exc


ProfileLiteral = Literal["development", "testing", "staging", "production"]
