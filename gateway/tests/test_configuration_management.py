"""Tests for Phase 9.7 centralized JSON/YAML/Env configuration, profiles, flags & reload."""

from __future__ import annotations

import json
from pathlib import Path

import pytest
from app.core.config import load_settings
from app.core.config_manager import load_centralized_config
from app.core.errors import ConfigurationError
from fastapi.testclient import TestClient


def test_config_precedence_yaml_json_override_and_env(
    tmp_path: Path,
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    override_json = tmp_path / "site_override.json"
    override_json.write_text(
        json.dumps(
            {
                "telemetry": {"site_name": "CUSTOM-SITE-JSON", "telemetry_rate_hz": 15.0},
                "features": {"ws_compression": False},
            }
        ),
        encoding="utf-8",
    )
    monkeypatch.setenv("FIREVISION_FEATURE_ENABLE_EXPERIMENTAL_AI_HOOKS", "true")
    monkeypatch.setenv("FIREVISION_TELEMETRY_RATE_HZ", "25.0")

    cfg = load_centralized_config(
        settings=load_settings(env="testing"),
        profile="testing",
        explicit_file=override_json,
    )
    assert cfg.profile == "testing"
    assert "profile:testing.json" in cfg.sources_applied
    assert "file:base.yaml" in cfg.sources_applied
    assert "override:site_override.json" in cfg.sources_applied
    assert cfg.telemetry.site_name == "CUSTOM-SITE-JSON"
    # Env overrides explicit file rate
    assert cfg.telemetry.telemetry_rate_hz == 25.0
    assert cfg.features.ws_compression is False
    assert cfg.features.enable_experimental_ai_hooks is True


def test_invalid_config_handling_rejects_malformed_files_and_bad_values(tmp_path: Path) -> None:
    bad_yaml = tmp_path / "broken.yaml"
    bad_yaml.write_text("gateway_port: [unclosed\n", encoding="utf-8")
    with pytest.raises(ConfigurationError, match="Malformed config file"):
        load_centralized_config(settings=load_settings(env="testing"), explicit_file=bad_yaml)

    bad_schema = tmp_path / "invalid_port.json"
    bad_schema.write_text(json.dumps({"gateway_port": 99999}), encoding="utf-8")
    with pytest.raises(ConfigurationError, match="validation failed"):
        load_centralized_config(settings=load_settings(env="testing"), explicit_file=bad_schema)

    bad_ext = tmp_path / "config.ini"
    bad_ext.write_text("[sec]\na=1\n", encoding="utf-8")
    with pytest.raises(ConfigurationError, match="Unsupported config format"):
        load_centralized_config(settings=load_settings(env="testing"), explicit_file=bad_ext)


def test_profile_switching_feature_flags_and_atomic_runtime_reload(
    client: TestClient,
    tmp_path: Path,
) -> None:
    full = client.get("/api/v1/configuration/full")
    assert full.status_code == 200
    initial = full.json()["data"]
    assert initial["profile"] == "testing"
    assert "profile:testing.json" in initial["sources_applied"]

    # Switch profile testing -> production
    prod = client.post("/api/v1/configuration/profile/production")
    assert prod.status_code == 200
    p_data = prod.json()["data"]
    assert p_data["profile"] == "production"
    assert p_data["config"]["docs_enabled"] is False
    assert p_data["config"]["log_format"] == "json"
    assert p_data["version"] > initial["version"]

    # Toggle feature flag live
    patched_flags = client.patch(
        "/api/v1/configuration/features",
        json={"enable_experimental_ai_hooks": True, "ws_delta_sync": False},
    )
    assert patched_flags.status_code == 200
    assert patched_flags.json()["data"]["enable_experimental_ai_hooks"] is True
    assert patched_flags.json()["data"]["ws_delta_sync"] is False

    # Failed reload MUST NOT corrupt active configuration (atomic guarantee)
    bad_file = tmp_path / "bad_reload.yaml"
    bad_file.write_text("telemetry:\n  telemetry_rate_hz: -5.0\n", encoding="utf-8")
    bad_reload = client.post(
        "/api/v1/configuration/reload",
        json={"configFile": str(bad_file)},
    )
    assert bad_reload.status_code == 500
    assert bad_reload.json()["code"] == "CONFIGURATION_ERROR"

    # Active profile & flags remain untouched after failed reload
    still_flags = client.get("/api/v1/configuration/features").json()["data"]
    assert still_flags["enable_experimental_ai_hooks"] is True
    assert client.get("/api/v1/configuration/full").json()["data"]["profile"] == "production"

    # Unknown profile rejected cleanly with 422 VALIDATION_ERROR
    unknown_profile = client.post("/api/v1/configuration/profile/invalid_env")
    assert unknown_profile.status_code == 422
    assert unknown_profile.json()["code"] == "VALIDATION_ERROR"

    # Cleanly switch back to development profile
    dev = client.post("/api/v1/configuration/profile/development")
    assert dev.status_code == 200
    assert dev.json()["data"]["profile"] == "development"
    assert dev.json()["data"]["config"]["log_format"] == "console"
