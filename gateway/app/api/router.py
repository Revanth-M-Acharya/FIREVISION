"""Top-level router assembling root system probes and versioned /api/v1 endpoints."""

from __future__ import annotations

from fastapi import APIRouter

from app.api.v1.system import system_router
from app.core.config import GatewaySettings


def build_root_router(settings: GatewaySettings) -> APIRouter:
    """Assemble root probe routes alongside versioned /api/v1 endpoints."""
    root = APIRouter()
    root.include_router(system_router)
    root.include_router(system_router, prefix=settings.api_v1_prefix)
    return root
