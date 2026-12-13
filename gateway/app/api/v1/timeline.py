"""Mission and incident event timeline REST endpoints."""

from __future__ import annotations

from typing import Literal

from fastapi import APIRouter, Depends, Query

from app.api.v1._helpers import COMMON_ERROR_RESPONSES, ok_response
from app.dependencies.container import get_request_id, get_twin_service
from app.schemas.common import ApiResponse
from app.schemas.domain import MissionTimelineEvent
from app.services.simulation_store import TwinStateService

timeline_router = APIRouter(prefix="/timeline", tags=["Timeline"])


@timeline_router.get(
    "",
    response_model=ApiResponse[list[MissionTimelineEvent]],
    responses=COMMON_ERROR_RESPONSES,
    summary="Query Ordered Incident Timeline Events",
)
async def list_timeline_events(
    category: Literal["Mission", "Hazard", "Sensor", "Responder", "Replay", "Operator"]
    | None = Query(default=None),
    severity: Literal["Info", "Warning", "Critical"] | None = Query(default=None),
    offset: int = Query(default=0, ge=0),
    limit: int = Query(default=50, ge=1, le=200),
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[MissionTimelineEvent]]:
    return ok_response(
        twin.list_timeline(category=category, severity=severity, offset=offset, limit=limit),
        request_id,
    )
