"""Tests for GatewaySettings environment loading and validation."""

from __future__ import annotations

import pytest
from app.core.config import GatewaySettings, load_settings
from pydantic import ValidationError


def test_default_settings_load_cleanly() -> None:
    settings = load_settings(env="development")
    assert settings.env == "development"
    assert settings.gateway_port == 8000
    assert settings.api_v1_prefix == "/api/v1"
    assert settings.docs_enabled is True


def test_environment_variable_overrides(monkeypatch: pytest.MonkeyPatch) -> None:
    monkeypatch.setenv("FIREVISION_ENV", "production")
    monkeypatch.setenv("FIREVISION_GATEWAY_PORT", "9443")
    monkeypatch.setenv("FIREVISION_LOG_LEVEL", "warning")
    monkeypatch.setenv("FIREVISION_API_V1_PREFIX", "api/v1/")
    settings = GatewaySettings()
    assert settings.env == "production"
    assert settings.gateway_port == 9443
    assert settings.log_level == "WARNING"
    assert settings.api_v1_prefix == "/api/v1"


def test_invalid_port_rejected() -> None:
    with pytest.raises(ValidationError):
        load_settings(gateway_port=70000)
