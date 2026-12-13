"""Facility REST endpoints: AMC-01 structure, floors, rooms, zones, and egress."""

from __future__ import annotations

from fastapi import APIRouter, Depends, Query

from app.api.v1._helpers import COMMON_ERROR_RESPONSES, ok_response
from app.dependencies.container import get_request_id, get_twin_service
from app.schemas.common import ApiResponse
from app.schemas.domain import (
    BuildingModel,
    ElevatorModel,
    ExitModel,
    FacilitySummary,
    FloorModel,
    RoomModel,
    StaircaseModel,
    ZoneModel,
)
from app.services.simulation_store import TwinStateService

facility_router = APIRouter(prefix="/facility", tags=["Facility"])


@facility_router.get(
    "",
    response_model=ApiResponse[BuildingModel],
    responses=COMMON_ERROR_RESPONSES,
    summary="Full Digital Building Model",
)
async def get_facility(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[BuildingModel]:
    return ok_response(twin.get_building(), request_id)


@facility_router.get(
    "/summary",
    response_model=ApiResponse[FacilitySummary],
    responses=COMMON_ERROR_RESPONSES,
    summary="Facility Structural Summary",
)
async def get_facility_summary(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[FacilitySummary]:
    return ok_response(twin.get_facility_summary(), request_id)


@facility_router.get(
    "/floors",
    response_model=ApiResponse[list[FloorModel]],
    responses=COMMON_ERROR_RESPONSES,
    summary="List Facility Floors",
)
async def list_floors(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[FloorModel]]:
    return ok_response(twin.get_building().floors, request_id)


@facility_router.get(
    "/floors/{floor_id}",
    response_model=ApiResponse[FloorModel],
    responses=COMMON_ERROR_RESPONSES,
    summary="Get Floor by ID",
)
async def get_floor(
    floor_id: int,
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[FloorModel]:
    return ok_response(twin.get_floor(floor_id), request_id)


@facility_router.get(
    "/rooms",
    response_model=ApiResponse[list[RoomModel]],
    responses=COMMON_ERROR_RESPONSES,
    summary="List Facility Rooms",
)
async def list_rooms(
    floor_id: int | None = Query(default=None, ge=1, description="Filter rooms by floor ID."),
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[RoomModel]]:
    rooms = twin.get_building().rooms
    if floor_id is not None:
        rooms = [r for r in rooms if r.floorId == floor_id]
    return ok_response(rooms, request_id)


@facility_router.get(
    "/rooms/{room_id}",
    response_model=ApiResponse[RoomModel],
    responses=COMMON_ERROR_RESPONSES,
    summary="Get Room by ID",
)
async def get_room(
    room_id: int,
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[RoomModel]:
    return ok_response(twin.get_room(room_id), request_id)


@facility_router.get(
    "/zones",
    response_model=ApiResponse[list[ZoneModel]],
    responses=COMMON_ERROR_RESPONSES,
    summary="List Fire/Smoke Compartment Zones",
)
async def list_zones(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[ZoneModel]]:
    return ok_response(twin.get_building().zones, request_id)


@facility_router.get(
    "/staircases",
    response_model=ApiResponse[list[StaircaseModel]],
    responses=COMMON_ERROR_RESPONSES,
    summary="List Staircases & Roof Access",
)
async def list_staircases(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[StaircaseModel]]:
    return ok_response(twin.get_building().staircases, request_id)


@facility_router.get(
    "/elevators",
    response_model=ApiResponse[list[ElevatorModel]],
    responses=COMMON_ERROR_RESPONSES,
    summary="List Elevators & Fire Service Lifts",
)
async def list_elevators(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[ElevatorModel]]:
    return ok_response(twin.get_building().elevators, request_id)


@facility_router.get(
    "/exits",
    response_model=ApiResponse[list[ExitModel]],
    responses=COMMON_ERROR_RESPONSES,
    summary="List Emergency Egress Exits",
)
async def list_exits(
    twin: TwinStateService = Depends(get_twin_service),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[ExitModel]]:
    return ok_response(twin.get_building().exits, request_id)
