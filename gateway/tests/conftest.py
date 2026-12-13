"""Shared pytest fixtures for FireVision Gateway test suite."""

from __future__ import annotations

from collections.abc import Iterator

import pytest
from app.core.config import GatewaySettings, load_settings
from app.main import create_app
from fastapi.testclient import TestClient


@pytest.fixture()
def test_settings() -> GatewaySettings:
    """Provide isolated deterministic testing configuration."""
    return load_settings(
        env="testing",
        log_level="DEBUG",
        log_format="console",
        gateway_port=8091,
        docs_enabled=True,
    )


@pytest.fixture()
def client(test_settings: GatewaySettings) -> Iterator[TestClient]:
    """Yield TestClient with full FastAPI lifespan startup & shutdown executed."""
    app = create_app(test_settings)
    with TestClient(app) as test_client:
        yield test_client
