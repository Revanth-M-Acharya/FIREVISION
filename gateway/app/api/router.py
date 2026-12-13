"""Top-level router assembling root system probes and versioned /api/v1 endpoints."""

from __future__ import annotations

from fastapi import APIRouter

from app.api.v1.camera import camera_router
from app.api.v1.configuration import configuration_router
from app.api.v1.facility import facility_router
from app.api.v1.fire import fire_router
from app.api.v1.firefighters import firefighters_router
from app.api.v1.monitoring import monitoring_router
from app.api.v1.qnx import qnx_router
from app.api.v1.replay import replay_router
from app.api.v1.robots import robots_router
from app.api.v1.sensors import sensors_router
from app.api.v1.simulation import simulation_router
from app.api.v1.snapshots import snapshots_router
from app.api.v1.sync import sync_router
from app.api.v1.system import system_router
from app.api.v1.telemetry import telemetry_router
from app.api.v1.timeline import timeline_router
from app.api.v1.victims import victims_router
from app.api.v1.ws import stream_router
from app.core.config import GatewaySettings


def build_root_router(settings: GatewaySettings) -> APIRouter:
    """Assemble root probe routes alongside versioned /api/v1 REST routers."""
    root = APIRouter()
    root.include_router(system_router)

    v1 = APIRouter(prefix=settings.api_v1_prefix)
    for router in (
        system_router,
        facility_router,
        snapshots_router,
        sensors_router,
        fire_router,
        victims_router,
        robots_router,
        firefighters_router,
        camera_router,
        replay_router,
        timeline_router,
        simulation_router,
        configuration_router,
        telemetry_router,
        stream_router,
        sync_router,
        qnx_router,
        monitoring_router,
    ):
        v1.include_router(router)

    root.include_router(v1)
    return root
