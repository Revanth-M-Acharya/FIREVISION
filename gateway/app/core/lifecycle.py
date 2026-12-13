"""FastAPI application lifespan controller managing startup & shutdown."""

from __future__ import annotations

from collections.abc import AsyncIterator
from contextlib import asynccontextmanager

from fastapi import FastAPI

from app.core.logging import get_logger
from app.services.base import ServiceRegistry

_LOGGER = get_logger("lifecycle")


@asynccontextmanager
async def gateway_lifespan(app: FastAPI) -> AsyncIterator[None]:
    """Start registered services before traffic and stop cleanly on shutdown."""
    registry: ServiceRegistry = app.state.registry
    _LOGGER.info(
        "Starting FireVision Gateway (env=%s, port=%s)",
        app.state.settings.env,
        app.state.settings.gateway_port,
    )
    await registry.start_all()
    try:
        yield
    finally:
        _LOGGER.info("Shutting down FireVision Gateway")
        await registry.stop_all()
