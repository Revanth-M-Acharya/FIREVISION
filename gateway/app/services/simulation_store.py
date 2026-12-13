"""Deterministic AMC-01 facility & 40-tick Digital Twin state service for REST APIs."""

from __future__ import annotations

import json
import time
from datetime import UTC, datetime
from typing import Literal

from app.core.config import GatewaySettings
from app.core.errors import (
    BadRequestGatewayError,
    ConflictGatewayError,
    ResourceNotFoundError,
)
from app.schemas.domain import (
    BlackBoxBookmark,
    BookmarkCreateRequest,
    BuildingModel,
    CameraState,
    CameraUpdateRequest,
    CommandRecommendation,
    CorridorModel,
    DigitalTwinSnapshot,
    DoorModel,
    ElevatorModel,
    ExitModel,
    FacilitySummary,
    FirefighterState,
    FireHazardCell,
    FloorModel,
    FootprintRect,
    GasCloud,
    GatewayRuntimeConfigResponse,
    GatewayRuntimeConfigUpdate,
    HazardAggregateResponse,
    HeatCell,
    MetricsSnapshotResponse,
    MissionAssignmentRecord,
    MissionItem,
    MissionTimelineEvent,
    OccupantState,
    PerformanceMetrics,
    Point2D,
    Point3D,
    ReplayControlRequest,
    ReplayState,
    RobotState,
    RobotStateUpdateRequest,
    RoomModel,
    SafeRoute,
    SensorState,
    SimulationControlStatus,
    SmokePlume,
    SnapshotVersions,
    StaircaseModel,
    StatisticsSummary,
    SystemStatusResponse,
    WindowModel,
    ZoneModel,
)
from app.schemas.system import ServiceHealthItem, ServiceState

_BASE_TIMESTAMP_MS = 1765620000000


def fnv1a_hex(raw: str) -> str:
    """Compute 64-bit FNV-1a digest matching frontend/src/utils/fnv1a.ts."""
    digest = 0xCBF29CE484222325
    prime = 0x100000001B3
    mask = 0xFFFFFFFFFFFFFFFF
    for ch in raw:
        digest ^= ord(ch) & 0xFF
        digest = (digest * prime) & mask
    return f"{digest:016x}"


def compute_snapshot_integrity_digest(
    *,
    incident_id: str,
    tick: int,
    timestamp_ms: int,
    versions: SnapshotVersions,
    mission_count: int,
    fire_count: int,
    occupant_count: int,
    responder_count: int,
) -> str:
    """Compute canonical digest verified by frontend SnapshotAdapter."""
    payload = {
        "incidentId": incident_id,
        "tick": tick,
        "timestampMs": timestamp_ms,
        "versions": versions.model_dump(mode="json"),
        "missionCount": mission_count,
        "fireCount": fire_count,
        "occupantCount": occupant_count,
        "responderCount": responder_count,
    }
    return fnv1a_hex(json.dumps(payload, separators=(",", ":")))


def _rect(x1: float, y1: float, x2: float, y2: float) -> list[Point2D]:
    return [
        Point2D(x=x1, y=y1),
        Point2D(x=x2, y=y1),
        Point2D(x=x2, y=y2),
        Point2D(x=x1, y=y2),
    ]


def _build_amc01_building(site_name: str) -> BuildingModel:
    return BuildingModel(
        schemaVersion="1.0.0",
        id=901,
        name="ASTRAFORGE ADVANCED MANUFACTURING COMPLEX (AMC-01)",
        classification="Industrial",
        siteName=site_name,
        provenanceKind="GatewayLive",
        floors=[
            FloorModel(
                id=1,
                orderIndex=0,
                label="G",
                kind="Ground",
                elevationM=0.0,
                heightM=6.2,
                footprint=FootprintRect(x=0.0, y=0.0, widthM=140.0, heightM=84.0),
            ),
            FloorModel(
                id=2,
                orderIndex=1,
                label="1",
                kind="Standard",
                elevationM=6.8,
                heightM=5.8,
                footprint=FootprintRect(x=0.0, y=0.0, widthM=140.0, heightM=84.0),
            ),
            FloorModel(
                id=3,
                orderIndex=2,
                label="2",
                kind="Standard",
                elevationM=13.2,
                heightM=5.0,
                footprint=FootprintRect(x=0.0, y=0.0, widthM=140.0, heightM=84.0),
            ),
            FloorModel(
                id=4,
                orderIndex=3,
                label="M",
                kind="Mechanical",
                elevationM=18.8,
                heightM=4.4,
                footprint=FootprintRect(x=14.0, y=10.0, widthM=112.0, heightM=64.0),
            ),
        ],
        zones=[
            ZoneModel(
                id=10,
                floorId=1,
                name="Zone-G Power, Pump & Receiving",
                classification="FireCompartment",
                boundary=_rect(0, 0, 74, 84),
                isolated=False,
                hazardScore=0.25,
                memberRooms=[101, 102, 104, 105, 107, 108, 109, 110, 111],
            ),
            ZoneModel(
                id=20,
                floorId=2,
                name="Zone-1 Thermal Lab, Battery & Production",
                classification="FireCompartment",
                boundary=_rect(0, 0, 96, 48),
                isolated=False,
                hazardScore=0.84,
                memberRooms=[201, 202, 203, 205, 206, 207, 208],
            ),
            ZoneModel(
                id=30,
                floorId=3,
                name="Zone-2 R&D Labs, Control & Medical",
                classification="SmokeZone",
                boundary=_rect(0, 0, 140, 84),
                isolated=True,
                hazardScore=0.41,
                memberRooms=[301, 302, 303, 304, 305, 401],
            ),
        ],
        rooms=[
            RoomModel(
                id=101,
                floorId=1,
                zoneId=10,
                label="Main Reception & Security Desk",
                type="Lobby",
                ceilingHeightM=6.0,
                boundary=_rect(2, 2, 26, 34),
                hasWindow=True,
            ),
            RoomModel(
                id=102,
                floorId=1,
                zoneId=10,
                label="Site Security Control Office",
                type="Security",
                ceilingHeightM=5.6,
                boundary=_rect(28, 2, 46, 34),
                hasWindow=True,
            ),
            RoomModel(
                id=109,
                floorId=1,
                zoneId=10,
                label="Emergency Control Room",
                type="Security",
                ceilingHeightM=5.6,
                boundary=_rect(48, 2, 70, 34),
                hasWindow=True,
            ),
            RoomModel(
                id=110,
                floorId=1,
                zoneId=10,
                label="Campus Fire Station Bay",
                type="Emergency",
                ceilingHeightM=5.8,
                boundary=_rect(72, 2, 96, 34),
            ),
            RoomModel(
                id=104,
                floorId=1,
                zoneId=10,
                label="Loading Dock & Truck Bay",
                type="Logistics",
                ceilingHeightM=5.8,
                boundary=_rect(98, 2, 138, 34),
            ),
            RoomModel(
                id=105,
                floorId=1,
                zoneId=10,
                label="Main Electrical Room",
                type="Utility",
                ceilingHeightM=5.4,
                boundary=_rect(2, 48, 26, 82),
            ),
            RoomModel(
                id=108,
                floorId=1,
                zoneId=10,
                label="Fire Pump Room",
                type="Utility",
                ceilingHeightM=5.4,
                boundary=_rect(54, 48, 76, 82),
            ),
            RoomModel(
                id=111,
                floorId=1,
                zoneId=10,
                label="Facility Maintenance Hall",
                type="Mechanical",
                ceilingHeightM=5.4,
                boundary=_rect(78, 48, 102, 82),
            ),
            RoomModel(
                id=107,
                floorId=1,
                zoneId=10,
                label="Autonomous Warehouse & Storage",
                type="Warehouse",
                ceilingHeightM=5.8,
                boundary=_rect(104, 48, 138, 82),
            ),
            RoomModel(
                id=201,
                floorId=2,
                zoneId=20,
                label="Thermal Lab 201",
                type="ChemicalLab",
                ceilingHeightM=5.4,
                boundary=_rect(2, 2, 34, 34),
                hasWindow=True,
            ),
            RoomModel(
                id=202,
                floorId=2,
                zoneId=20,
                label="Server Facility 202",
                type="Datacenter",
                ceilingHeightM=5.4,
                boundary=_rect(36, 2, 66, 34),
            ),
            RoomModel(
                id=205,
                floorId=2,
                zoneId=20,
                label="Production Line A",
                type="Assembly",
                ceilingHeightM=5.6,
                boundary=_rect(68, 2, 102, 34),
                hasWindow=True,
            ),
            RoomModel(
                id=206,
                floorId=2,
                zoneId=20,
                label="Production Line B & Packaging",
                type="Assembly",
                ceilingHeightM=5.6,
                boundary=_rect(104, 2, 138, 34),
                hasWindow=True,
            ),
            RoomModel(
                id=203,
                floorId=2,
                zoneId=20,
                label="Battery Manufacturing & Robotics Cells",
                type="BatteryManufacturing",
                ceilingHeightM=5.6,
                boundary=_rect(2, 48, 46, 82),
                hasWindow=True,
            ),
            RoomModel(
                id=207,
                floorId=2,
                zoneId=20,
                label="Assembly Hall & Machine Shop",
                type="Assembly",
                ceilingHeightM=5.6,
                boundary=_rect(48, 48, 92, 82),
            ),
            RoomModel(
                id=208,
                floorId=2,
                zoneId=20,
                label="Quality Inspection & Material Flow",
                type="Inspection",
                ceilingHeightM=5.4,
                boundary=_rect(94, 48, 138, 82),
                hasWindow=True,
            ),
            RoomModel(
                id=301,
                floorId=3,
                zoneId=30,
                label="Central AI Command & Control Room",
                type="Security",
                ceilingHeightM=4.8,
                boundary=_rect(2, 2, 38, 34),
                hasWindow=True,
            ),
            RoomModel(
                id=302,
                floorId=3,
                zoneId=30,
                label="Chemical R&D Lab & Medical Bay",
                type="CareRoom",
                ceilingHeightM=4.8,
                boundary=_rect(40, 2, 76, 34),
                hasWindow=True,
            ),
            RoomModel(
                id=303,
                floorId=3,
                zoneId=30,
                label="Battery R&D Chemistry Lab",
                type="ChemicalLab",
                ceilingHeightM=4.8,
                boundary=_rect(78, 2, 138, 34),
                hasWindow=True,
            ),
            RoomModel(
                id=304,
                floorId=3,
                zoneId=30,
                label="Electronics & Telemetry Testing Area",
                type="Datacenter",
                ceilingHeightM=4.8,
                boundary=_rect(2, 48, 68, 82),
                hasWindow=True,
            ),
            RoomModel(
                id=305,
                floorId=3,
                zoneId=30,
                label="Environmental Chamber & Conference Suite",
                type="Office",
                ceilingHeightM=4.6,
                boundary=_rect(70, 48, 138, 82),
                hasWindow=True,
            ),
            RoomModel(
                id=401,
                floorId=4,
                zoneId=30,
                label="Mechanical HVAC, Cooling & Water Plant",
                type="Mechanical",
                ceilingHeightM=4.2,
                boundary=_rect(16, 12, 76, 72),
            ),
            RoomModel(
                id=402,
                floorId=4,
                zoneId=30,
                label="Electrical Distribution Switchgear Loft",
                type="Utility",
                ceilingHeightM=4.0,
                boundary=_rect(78, 12, 124, 72),
            ),
        ],
        doors=[
            DoorModel(
                id=1,
                floorId=1,
                position=Point3D(x=22, y=0, z=41),
                widthM=2.6,
                heightM=3.2,
                rotationY=0,
                open=True,
                fireRated=True,
            ),
            DoorModel(
                id=2,
                floorId=1,
                position=Point3D(x=98, y=0, z=20),
                widthM=4.2,
                heightM=4.2,
                rotationY=1.5708,
                open=True,
                fireRated=False,
            ),
            DoorModel(
                id=3,
                floorId=2,
                position=Point3D(x=34, y=6.8, z=20),
                widthM=1.8,
                heightM=2.8,
                rotationY=1.5708,
                open=False,
                fireRated=True,
            ),
            DoorModel(
                id=4,
                floorId=2,
                position=Point3D(x=28, y=6.8, z=48),
                widthM=2.2,
                heightM=2.8,
                rotationY=0,
                open=True,
                fireRated=True,
            ),
            DoorModel(
                id=5,
                floorId=3,
                position=Point3D(x=38, y=13.2, z=24),
                widthM=1.8,
                heightM=2.6,
                rotationY=1.5708,
                open=False,
                fireRated=True,
            ),
        ],
        windows=[
            WindowModel(
                id=1,
                floorId=2,
                position=Point3D(x=18, y=6.8, z=0.4),
                widthM=12.0,
                heightM=2.4,
                rotationY=1.5708,
                breached=True,
            ),
            WindowModel(
                id=2,
                floorId=2,
                position=Point3D(x=85, y=6.8, z=83.6),
                widthM=16.0,
                heightM=2.4,
                rotationY=1.5708,
                breached=False,
            ),
        ],
        corridors=[
            CorridorModel(
                id=1,
                floorId=1,
                label="Ground Logistics & Command Spine",
                widthM=7.5,
                start=Point3D(x=2, y=0, z=41),
                end=Point3D(x=138, y=0, z=41),
            ),
            CorridorModel(
                id=2,
                floorId=2,
                label="Level 1 Production Spine",
                widthM=7.5,
                start=Point3D(x=2, y=6.8, z=41),
                end=Point3D(x=138, y=6.8, z=41),
            ),
            CorridorModel(
                id=3,
                floorId=3,
                label="Level 2 R&D Spine",
                widthM=7.0,
                start=Point3D(x=2, y=13.2, z=41),
                end=Point3D(x=138, y=13.2, z=41),
            ),
        ],
        staircases=[
            StaircaseModel(
                id=1,
                label="Stair-A West Core (Roof Access)",
                widthM=4.0,
                position=Point2D(x=8, y=41),
                enclosed=True,
                connectedFloors=[1, 2, 3, 4],
            ),
            StaircaseModel(
                id=2,
                label="Stair-B Central Core (Roof Access)",
                widthM=4.2,
                position=Point2D(x=70, y=41),
                enclosed=True,
                connectedFloors=[1, 2, 3, 4],
            ),
            StaircaseModel(
                id=3,
                label="Stair-C East Logistics Stairwell",
                widthM=4.0,
                position=Point2D(x=132, y=41),
                enclosed=True,
                connectedFloors=[1, 2, 3],
            ),
            StaircaseModel(
                id=4,
                label="Exterior Fire Escape South-East",
                widthM=3.2,
                position=Point2D(x=136, y=82),
                enclosed=False,
                connectedFloors=[1, 2, 3],
            ),
        ],
        elevators=[
            ElevatorModel(
                id=1,
                label="Lift 1 Heavy Cargo & Fire Service",
                cabWidthM=3.6,
                cabHeightM=3.4,
                position=Point2D(x=110, y=41),
                firefighterServiceCapable=True,
                servedFloors=[1, 2, 3, 4],
            ),
            ElevatorModel(
                id=2,
                label="Lift 2 Main Passenger Core",
                cabWidthM=3.0,
                cabHeightM=3.0,
                position=Point2D(x=22, y=41),
                firefighterServiceCapable=False,
                servedFloors=[1, 2, 3],
            ),
            ElevatorModel(
                id=3,
                label="Lift 3 Central Cleanroom Lift",
                cabWidthM=3.2,
                cabHeightM=3.0,
                position=Point2D(x=46, y=41),
                firefighterServiceCapable=True,
                servedFloors=[1, 2, 3, 4],
            ),
        ],
        exits=[
            ExitModel(
                id=1,
                floorId=1,
                label="Main West Lobby Exit",
                position=Point3D(x=14, y=0, z=0.4),
                widthM=3.2,
                blocked=False,
            ),
            ExitModel(
                id=2,
                floorId=1,
                label="South Central Muster Egress",
                position=Point3D(x=70, y=0, z=83.6),
                widthM=3.6,
                blocked=False,
            ),
            ExitModel(
                id=3,
                floorId=1,
                label="East Freight Bay Egress",
                position=Point3D(x=139.6, y=0, z=18),
                widthM=4.2,
                blocked=False,
            ),
            ExitModel(
                id=4,
                floorId=2,
                label="Level 1 South Balcony Egress",
                position=Point3D(x=70, y=6.8, z=83.6),
                widthM=2.8,
                blocked=False,
            ),
            ExitModel(
                id=5,
                floorId=1,
                label="North-West Lab Stair Egress",
                position=Point3D(x=14, y=0, z=83.6),
                widthM=2.8,
                blocked=True,
            ),
            ExitModel(
                id=6,
                floorId=2,
                label="Level 1 East Fire Escape Door",
                position=Point3D(x=136, y=6.8, z=82),
                widthM=2.6,
                blocked=False,
            ),
        ],
    )


def _generate_tick_snapshot(
    tick: int,
    building: BuildingModel,
    *,
    incident_id: str,
) -> DigitalTwinSnapshot:
    t = max(0, tick)
    spread = min(1.0, t / 28.0)
    ts_ms = _BASE_TIMESTAMP_MS + t * 1000
    versions = SnapshotVersions(
        contractVersion="1.0.0",
        bsmVersion=4 + (t // 12),
        graphVersion=12 + (t // 5),
        missionVersion=9 + (t // 6),
        snapshotVersion=t + 1,
    )

    fires = [
        FireHazardCell(
            id=1,
            floorId=2,
            roomId=201,
            position=Point3D(x=18.0, y=6.8, z=18.0),
            intensity=round(0.65 + 0.3 * spread, 3),
            heatReleaseKw=round(820 + 680 * spread, 2),
            radiusM=round(4.4 + 3.2 * spread, 3),
        ),
        FireHazardCell(
            id=2,
            floorId=2,
            roomId=203,
            position=Point3D(x=24.0, y=6.8, z=64.0),
            intensity=round(0.45 + 0.25 * spread, 3),
            heatReleaseKw=round(540 + 420 * spread, 2),
            radiusM=round(3.6 + 2.5 * spread, 3),
        ),
    ]

    smoke = [
        SmokePlume(
            id=1,
            floorId=2,
            roomId=201,
            position=Point3D(x=18.0, y=9.4, z=18.0),
            opacity=round(min(0.95, 0.55 + 0.35 * spread), 3),
            heightM=5.2,
            radiusM=round(8.0 + 4.5 * spread, 3),
        ),
        SmokePlume(
            id=2,
            floorId=2,
            roomId=203,
            position=Point3D(x=24.0, y=9.4, z=64.0),
            opacity=round(min(0.88, 0.45 + 0.32 * spread), 3),
            heightM=5.0,
            radiusM=round(7.0 + 3.8 * spread, 3),
        ),
    ]

    heat_cells = [
        HeatCell(
            id=1,
            floorId=2,
            roomId=201,
            center=Point3D(x=18.0, y=6.85, z=18.0),
            widthM=28.0,
            depthM=28.0,
            temperatureC=round(340 + 380 * spread, 2),
            normalizedHeat=round(min(1.0, 0.58 + 0.38 * spread), 3),
        ),
        HeatCell(
            id=2,
            floorId=2,
            roomId=203,
            center=Point3D(x=24.0, y=6.85, z=64.0),
            widthM=34.0,
            depthM=28.0,
            temperatureC=round(220 + 210 * spread, 2),
            normalizedHeat=round(min(1.0, 0.42 + 0.3 * spread), 3),
        ),
    ]

    gas_clouds = [
        GasCloud(
            id=1,
            floorId=2,
            roomId=201,
            position=Point3D(x=18.0, y=8.2, z=18.0),
            coPpm=round(480 + 520 * spread, 1),
            density=round(min(1.0, 0.48 + 0.36 * spread), 3),
            radiusM=9.5,
        ),
        GasCloud(
            id=2,
            floorId=2,
            roomId=202,
            position=Point3D(x=50.0, y=8.2, z=18.0),
            coPpm=round(145 + 190 * spread, 1),
            density=round(min(1.0, 0.22 + 0.25 * spread), 3),
            radiusM=8.0,
        ),
    ]

    sensors = [
        SensorState(
            id=1001,
            label="SMK-L1-201",
            kind="Smoke",
            floorId=2,
            roomId=201,
            position=Point3D(x=18.0, y=12.1, z=18.0),
            value=round(74.0 + 20.0 * spread, 2),
            unit="%obs",
            health="Healthy",
            confidence=0.97,
            updatedAtMs=ts_ms,
        ),
        SensorState(
            id=1002,
            label="THM-L1-201",
            kind="ThermalCamera",
            floorId=2,
            roomId=201,
            position=Point3D(x=12.0, y=12.1, z=14.0),
            value=round(340.0 + 380.0 * spread, 2),
            unit="C",
            health="Healthy",
            confidence=0.95,
            updatedAtMs=ts_ms,
        ),
        SensorState(
            id=1003,
            label="GAS-L1-202",
            kind="Gas",
            floorId=2,
            roomId=202,
            position=Point3D(x=50.0, y=12.1, z=18.0),
            value=round(145.0 + 190.0 * spread, 1),
            unit="ppm",
            health="Healthy",
            confidence=0.92,
            updatedAtMs=ts_ms,
        ),
        SensorState(
            id=1004,
            label="RDR-L1-203",
            kind="Radar",
            floorId=2,
            roomId=203,
            position=Point3D(x=24.0, y=11.9, z=64.0),
            value=2.0,
            unit="targets",
            health="Degraded" if t >= 20 else "Healthy",
            confidence=0.84,
            updatedAtMs=ts_ms,
        ),
        SensorState(
            id=1005,
            label="THM-L1-205",
            kind="ThermalCamera",
            floorId=2,
            roomId=205,
            position=Point3D(x=84.0, y=12.1, z=18.0),
            value=round(38.0 + 14.0 * spread, 2),
            unit="C",
            health="Healthy",
            confidence=0.98,
            updatedAtMs=ts_ms,
        ),
        SensorState(
            id=1006,
            label="SMK-L2-301",
            kind="Smoke",
            floorId=3,
            roomId=301,
            position=Point3D(x=20.0, y=17.8, z=18.0),
            value=round(8.0 + 18.0 * spread, 2),
            unit="%obs",
            health="Healthy",
            confidence=0.96,
            updatedAtMs=ts_ms,
        ),
    ]

    occupants = [
        OccupantState(
            id=1,
            label="Occupant-01",
            floorId=2,
            roomId=201,
            position=Point3D(x=28.0, y=6.8, z=26.0),
            bucket="Trapped",
            priorityScore=96.5,
            survivability=round(max(0.18, 0.88 - 0.55 * spread), 3),
            dangerIndex=round(min(0.98, 0.58 + 0.35 * spread), 3),
            trapped=True,
        ),
        OccupantState(
            id=2,
            label="Occupant-02",
            floorId=2,
            roomId=202,
            position=Point3D(x=52.0, y=6.8, z=22.0),
            bucket="Critical",
            priorityScore=88.0,
            survivability=round(max(0.32, 0.9 - 0.42 * spread), 3),
            dangerIndex=round(min(0.92, 0.44 + 0.35 * spread), 3),
            trapped=False,
        ),
        OccupantState(
            id=3,
            label="Occupant-03",
            floorId=2,
            roomId=203,
            position=Point3D(x=32.0, y=6.8, z=66.0),
            bucket="High",
            priorityScore=74.0,
            survivability=0.81,
            dangerIndex=0.49,
            trapped=False,
        ),
        OccupantState(
            id=4,
            label="Occupant-04",
            floorId=3,
            roomId=302,
            position=Point3D(x=58.0, y=13.2, z=20.0),
            bucket="Medium",
            priorityScore=48.0,
            survivability=0.94,
            dangerIndex=0.18,
            trapped=False,
        ),
        OccupantState(
            id=5,
            label="Occupant-05",
            floorId=1,
            roomId=107,
            position=Point3D(x=120.0, y=0.0, z=66.0),
            bucket="Low",
            priorityScore=24.0,
            survivability=0.98,
            dangerIndex=0.06,
            trapped=False,
        ),
        OccupantState(
            id=6,
            label="Occupant-06",
            floorId=1,
            roomId=101,
            position=Point3D(x=14.0, y=0.0, z=14.0),
            bucket="AlreadySafe",
            priorityScore=5.0,
            survivability=1.0,
            dangerIndex=0.0,
            trapped=False,
        ),
    ]

    firefighters = [
        FirefighterState(
            id=1,
            callsign="E1-LEAD",
            floorId=2,
            roomId=201,
            position=Point3D(x=14.0 + 8.0 * spread, y=6.8, z=41.0),
            state="InteriorAttack",
            scbaPressureBar=round(278.0 - 46.0 * spread, 1),
            scbaRemainingS=int(1620 - 380 * spread),
            heartRateBpm=int(134 + 26 * spread),
            missionId=2,
            acknowledged=True,
        ),
        FirefighterState(
            id=2,
            callsign="E1-RESCUE",
            floorId=2,
            roomId=201,
            position=Point3D(x=24.0 + 4.0 * spread, y=6.8, z=36.0 - 6.0 * spread),
            state="SearchAndRescue",
            scbaPressureBar=round(274.0 - 48.0 * spread, 1),
            scbaRemainingS=int(1590 - 400 * spread),
            heartRateBpm=int(140 + 24 * spread),
            missionId=1,
            acknowledged=True,
        ),
        FirefighterState(
            id=3,
            callsign="L2-VENT",
            floorId=2,
            roomId=205,
            position=Point3D(x=74.0, y=6.8, z=41.0),
            state="EnRoute",
            scbaPressureBar=round(288.0 - 20.0 * spread, 1),
            scbaRemainingS=int(1720 - 180 * spread),
            heartRateBpm=118,
            missionId=4,
            acknowledged=True,
        ),
        FirefighterState(
            id=4,
            callsign="RIT-ALPHA",
            floorId=1,
            roomId=101,
            position=Point3D(x=14.0, y=0.0, z=41.0),
            state="RITStandby",
            scbaPressureBar=295.0,
            scbaRemainingS=1850,
            heartRateBpm=94,
            missionId=5,
            acknowledged=True,
        ),
    ]

    routes = [
        SafeRoute(
            id=1,
            label="Primary Rescue Path -> Thermal Lab 201",
            missionId=1,
            floorId=2,
            kind="Mission",
            waypoints=[
                Point3D(x=70.0, y=7.1, z=41.0),
                Point3D(x=34.0, y=7.1, z=41.0),
                Point3D(x=28.0, y=7.1, z=26.0),
            ],
            totalDistanceM=57.0,
            estimatedTimeS=38.0,
            maxHazard=0.62,
        ),
        SafeRoute(
            id=2,
            label="South-East Exterior Egress Line",
            missionId=3,
            floorId=2,
            kind="Safe",
            waypoints=[
                Point3D(x=74.0, y=7.1, z=41.0),
                Point3D(x=130.0, y=7.1, z=41.0),
                Point3D(x=136.0, y=7.1, z=82.0),
            ],
            totalDistanceM=97.0,
            estimatedTimeS=54.0,
            maxHazard=0.14,
        ),
    ]

    missions = [
        MissionItem(
            id=1,
            parentMissionId=None,
            childMissionIds=[2, 6],
            kind="Rescue",
            priority="ImmediateLifeSafety",
            status="Executing",
            title="Extract trapped occupant in Thermal Lab 201",
            floorId=2,
            roomId=201,
            assigneeCallsign="E1-RESCUE",
            routeId=1,
            progressRatio=round(min(0.95, 0.25 + 0.65 * spread), 2),
            confidence=0.94,
            reason="Thermal Lab 201 exceeds survivability threshold with confirmed trapped person.",
            evidence=["SMK-L1-201 > 70%obs", "THM-L1-201 > 340C", "Stair-B verified clear"],
            updatedAtMs=ts_ms,
        ),
        MissionItem(
            id=2,
            parentMissionId=1,
            childMissionIds=[],
            kind="Suppression",
            priority="Critical",
            status="Executing",
            title="Knock down Thermal Lab 201 flame front",
            floorId=2,
            roomId=201,
            assigneeCallsign="E1-LEAD",
            routeId=1,
            progressRatio=round(min(0.9, 0.2 + 0.6 * spread), 2),
            confidence=0.91,
            reason="Shield rescue egress corridor during extraction.",
            evidence=["HRR >= 820 kW", "Fire Pump at 8.2 bar"],
            updatedAtMs=ts_ms,
        ),
        MissionItem(
            id=3,
            parentMissionId=None,
            childMissionIds=[],
            kind="Evacuation",
            priority="High",
            status="Assigned",
            title="Evacuate Level 1 Assembly & Robotics Wing",
            floorId=2,
            roomId=203,
            assigneeCallsign="L2-VENT",
            routeId=2,
            progressRatio=round(min(1.0, 0.35 + 0.5 * spread), 2),
            confidence=0.89,
            reason="Battery cell bank E-stop triggered adjacent to smoke plume.",
            evidence=["E-Stop interlocked", "East Stair C clear"],
            updatedAtMs=ts_ms,
        ),
        MissionItem(
            id=4,
            parentMissionId=None,
            childMissionIds=[],
            kind="Search",
            priority="Critical",
            status="Executing",
            title="Clear Server Facility 202 and adjacent corridor",
            floorId=2,
            roomId=202,
            assigneeCallsign="L2-VENT",
            routeId=2,
            progressRatio=0.42,
            confidence=0.87,
            reason="Rising CO ppm detected in Server Facility 202.",
            evidence=["GAS-L1-202 elevated"],
            updatedAtMs=ts_ms,
        ),
        MissionItem(
            id=5,
            parentMissionId=None,
            childMissionIds=[],
            kind="Monitor",
            priority="Medium",
            status="Executing",
            title="Maintain West Stair-A RIT standby readiness",
            floorId=1,
            roomId=101,
            assigneeCallsign="RIT-ALPHA",
            routeId=None,
            progressRatio=1.0,
            confidence=0.98,
            reason="Rapid Intervention Team staged for interior attack crew.",
            evidence=["SCBA 295 bar"],
            updatedAtMs=ts_ms,
        ),
        MissionItem(
            id=6,
            parentMissionId=1,
            childMissionIds=[],
            kind="Medical",
            priority="Critical",
            status="Queued",
            title="Prepare South EMS Ambulance triage bay",
            floorId=1,
            roomId=110,
            assigneeCallsign=None,
            routeId=None,
            progressRatio=0.15,
            confidence=0.93,
            reason="Immediate ALS transfer upon Occupant-01 extraction.",
            evidence=["EMS Unit 4 staged"],
            updatedAtMs=ts_ms,
        ),
    ]

    assignments = [
        MissionAssignmentRecord(
            id=1,
            missionId=1,
            primaryCallsign="E1-RESCUE",
            backupCallsigns=["E1-LEAD"],
            ritCallsign="RIT-ALPHA",
            workloadScore=0.72,
            scbaMarginS=1200,
        ),
        MissionAssignmentRecord(
            id=2,
            missionId=2,
            primaryCallsign="E1-LEAD",
            backupCallsigns=["L2-VENT"],
            ritCallsign="RIT-ALPHA",
            workloadScore=0.68,
            scbaMarginS=1240,
        ),
    ]

    recommendations = [
        CommandRecommendation(
            id=1,
            kind="Ventilation",
            title="Open Level M East Roof Exhaust Dampers",
            reason="Reduce smoke accumulation along Level 1 Central Spine.",
            floorId=2,
            roomId=201,
            priority="High",
            confidence=0.88,
            evidence=["SMK-L1-201 rising", "Stair-B pressurized"],
            advisoryOnly=True,
            operatorDecision="Pending",
        ),
        CommandRecommendation(
            id=2,
            kind="Isolation",
            title="Verify Zone-1 Battery Cell 480V Shunt Trip",
            reason="Prevent electrical arc reignition near Robot Cell R-1..R-3.",
            floorId=2,
            roomId=203,
            priority="Critical",
            confidence=0.93,
            evidence=["Zone-1 Thermal Alarm"],
            advisoryOnly=True,
            operatorDecision="Approved",
            operatorReason="Confirmed via SCADA panel",
        ),
    ]

    timeline = [
        MissionTimelineEvent(
            sequence=1,
            tick=max(0, t - 2),
            timestampMs=ts_ms - 2000,
            category="Hazard",
            missionId=1,
            severity="Critical",
            summary="Thermal threshold exceeded inside Thermal Lab 201",
            source="gateway-sim-archive",
            bsmVersion=versions.bsmVersion,
            graphVersion=versions.graphVersion,
        ),
        MissionTimelineEvent(
            sequence=2,
            tick=t,
            timestampMs=ts_ms,
            category="Mission",
            missionId=1,
            severity="Info",
            summary=f"Snapshot tick={t} synced via FireVision Gateway REST store",
            source="firevision-gateway",
            bsmVersion=versions.bsmVersion,
            graphVersion=versions.graphVersion,
        ),
    ]

    metrics = PerformanceMetrics(
        missionGenerationMs=4.6,
        incrementalReplanMs=2.1,
        recommendationMs=1.4,
        victimCount=len(occupants),
        responderCount=len(firefighters),
        missionCount=len(missions),
    )

    digest = compute_snapshot_integrity_digest(
        incident_id=incident_id,
        tick=t,
        timestamp_ms=ts_ms,
        versions=versions,
        mission_count=len(missions),
        fire_count=len(fires),
        occupant_count=len(occupants),
        responder_count=len(firefighters),
    )

    return DigitalTwinSnapshot(
        incidentId=incident_id,
        simulated=True,
        sourceMode="FastApiGateway",
        tick=t,
        timestampMs=ts_ms,
        feedAgeMs=12,
        feedStatus="Nominal",
        versions=versions,
        building=building,
        sensors=sensors,
        fires=fires,
        smoke=smoke,
        heatCells=heat_cells,
        gasClouds=gas_clouds,
        occupants=occupants,
        firefighters=firefighters,
        routes=routes,
        missions=missions,
        assignments=assignments,
        recommendations=recommendations,
        timeline=timeline,
        metrics=metrics,
        checksumFnv1a=digest,
    )


def _initial_robots() -> list[RobotState]:
    return [
        RobotState(
            id=1,
            code="R-1",
            name="Battery Assembly Robot R-1",
            kind="ArticulatedArm",
            department="Battery Manufacturing & Robotics Cells",
            floorId=2,
            roomId=203,
            position=Point3D(x=14.0, y=6.8, z=60.0),
            operationalState="EmergencyStop",
            estopEngaged=True,
            temperatureC=68.4,
            powerDrawKw=0.0,
        ),
        RobotState(
            id=2,
            code="R-2",
            name="Battery Assembly Robot R-2",
            kind="ArticulatedArm",
            department="Battery Manufacturing & Robotics Cells",
            floorId=2,
            roomId=203,
            position=Point3D(x=24.0, y=6.8, z=60.0),
            operationalState="EmergencyStop",
            estopEngaged=True,
            temperatureC=64.1,
            powerDrawKw=0.0,
        ),
        RobotState(
            id=3,
            code="R-3",
            name="Battery Assembly Robot R-3",
            kind="ArticulatedArm",
            department="Battery Manufacturing & Robotics Cells",
            floorId=2,
            roomId=203,
            position=Point3D(x=34.0, y=6.8, z=60.0),
            operationalState="EmergencyStop",
            estopEngaged=True,
            temperatureC=52.8,
            powerDrawKw=0.0,
        ),
        RobotState(
            id=4,
            code="R-4",
            name="Precision Weld Gantry R-4",
            kind="ArticulatedArm",
            department="Assembly Hall & Machine Shop",
            floorId=2,
            roomId=207,
            position=Point3D(x=62.0, y=6.8, z=62.0),
            operationalState="Standby",
            estopEngaged=False,
            temperatureC=34.2,
            powerDrawKw=1.8,
        ),
        RobotState(
            id=5,
            code="AGV-01",
            name="Autonomous Pallet AGV-01",
            kind="AutonomousAGV",
            department="Autonomous Warehouse & Storage",
            floorId=1,
            roomId=107,
            position=Point3D(x=114.0, y=0.0, z=58.0),
            operationalState="Paused",
            estopEngaged=False,
            temperatureC=29.5,
            powerDrawKw=0.6,
        ),
        RobotState(
            id=6,
            code="AGV-02",
            name="Autonomous Pallet AGV-02",
            kind="AutonomousAGV",
            department="Autonomous Warehouse & Storage",
            floorId=1,
            roomId=107,
            position=Point3D(x=126.0, y=0.0, z=66.0),
            operationalState="Running",
            estopEngaged=False,
            temperatureC=31.0,
            powerDrawKw=2.4,
        ),
    ]


class TwinStateService:
    """In-memory deterministic Digital Twin REST store compliant with ManagedService."""

    TOTAL_TICKS: int = 40

    def __init__(self, *, settings: GatewaySettings, incident_id: str = "INC-2026-GW-0901") -> None:
        self._settings = settings
        self._incident_id = incident_id
        self._state: ServiceState = "registered"
        self._started_monotonic = time.monotonic()
        self._site_name = settings.site_name
        self._telemetry_rate_hz = 10.0

        self._building = _build_amc01_building(self._site_name)
        self._frames: list[DigitalTwinSnapshot] = [
            _generate_tick_snapshot(i, self._building, incident_id=self._incident_id)
            for i in range(self.TOTAL_TICKS)
        ]

        self._current_tick = 12
        self._simulation_running = False
        self._replay_mode = False
        self._replay_playing = False
        self._playback_speed = 1.0
        self._robots: list[RobotState] = _initial_robots()
        self._bookmarks: list[BlackBoxBookmark] = [
            BlackBoxBookmark(
                id="bm-initial-12",
                tick=12,
                label="Thermal Lab 201 flashover escalation checkpoint",
                createdAtMs=_BASE_TIMESTAMP_MS + 12000,
            )
        ]
        self._camera = CameraState(
            preset="Isometric",
            selectedFloorId=2,
            selectedRoomId=201,
            selectedFirefighterId=None,
            floorIsolationOnly=False,
            fovDeg=44.0,
            updatedAtUtc=datetime.now(tz=UTC),
        )
        self._requests_served = 0

    @property
    def service_name(self) -> str:
        return "twin_state"

    @property
    def is_critical(self) -> bool:
        return True

    async def start(self) -> None:
        self._started_monotonic = time.monotonic()
        self._state = "running"

    async def stop(self) -> None:
        self._state = "stopped"

    def health_status(self) -> ServiceHealthItem:
        return ServiceHealthItem(
            name=self.service_name,
            state=self._state,
            critical=self.is_critical,
            detail=f"{len(self._frames)} deterministic ticks indexed for {self._site_name}",
        )

    def record_request(self) -> None:
        self._requests_served += 1

    # ---------------- Snapshots & Facility ----------------

    def latest_snapshot(self) -> DigitalTwinSnapshot:
        mode: Literal["MockSimulation", "FastApiGateway", "ReplayArchive"] = (
            "ReplayArchive" if self._replay_mode else "FastApiGateway"
        )
        snap = self._frames[self._current_tick]
        if snap.sourceMode != mode:
            return snap.model_copy(update={"sourceMode": mode})
        return snap

    def snapshot_by_tick(self, tick: int) -> DigitalTwinSnapshot:
        if tick < 0 or tick >= len(self._frames):
            raise ResourceNotFoundError(
                f"Snapshot tick {tick} out of bounds (valid: 0..{len(self._frames) - 1})"
            )
        return self._frames[tick]

    def list_snapshots(self, *, offset: int = 0, limit: int = 20) -> list[DigitalTwinSnapshot]:
        return self._frames[offset : offset + limit]

    def get_building(self) -> BuildingModel:
        return self._building

    def get_facility_summary(self) -> FacilitySummary:
        return FacilitySummary(
            id=self._building.id,
            name=self._building.name,
            siteName=self._building.siteName,
            classification=self._building.classification,
            provenanceKind=self._building.provenanceKind,
            floorCount=len(self._building.floors),
            roomCount=len(self._building.rooms),
            zoneCount=len(self._building.zones),
            staircaseCount=len(self._building.staircases),
            elevatorCount=len(self._building.elevators),
            exitCount=len(self._building.exits),
        )

    def get_floor(self, floor_id: int) -> FloorModel:
        for fl in self._building.floors:
            if fl.id == floor_id:
                return fl
        raise ResourceNotFoundError(f"Floor id={floor_id} not found")

    def get_room(self, room_id: int) -> RoomModel:
        for room in self._building.rooms:
            if room.id == room_id:
                return room
        raise ResourceNotFoundError(f"Room id={room_id} not found")

    # ---------------- Domain Queries ----------------

    def list_sensors(
        self,
        *,
        floor_id: int | None = None,
        kind: str | None = None,
        health: str | None = None,
    ) -> list[SensorState]:
        items = self.latest_snapshot().sensors
        if floor_id is not None:
            items = [s for s in items if s.floorId == floor_id]
        if kind is not None:
            items = [s for s in items if s.kind == kind]
        if health is not None:
            items = [s for s in items if s.health == health]
        return items

    def get_sensor(self, sensor_id: int) -> SensorState:
        for sensor in self.latest_snapshot().sensors:
            if sensor.id == sensor_id:
                return sensor
        raise ResourceNotFoundError(f"Sensor id={sensor_id} not found")

    def update_sensor_reading(
        self,
        sensor_id: int,
        *,
        value: float,
        unit: str | None = None,
    ) -> SensorState | None:
        """Update sensor value/unit in-place across the active tick frame safely."""
        frame = self._frames[self._current_tick]
        updated_item: SensorState | None = None
        new_sensors: list[SensorState] = []
        for s in frame.sensors:
            if s.id == sensor_id:
                updated_item = s.model_copy(update={"value": value, "unit": unit or s.unit})
                new_sensors.append(updated_item)
            else:
                new_sensors.append(s)
        if updated_item is not None:
            self._frames[self._current_tick] = frame.model_copy(update={"sensors": new_sensors})
        return updated_item

    def get_hazards(self) -> HazardAggregateResponse:
        snap = self.latest_snapshot()
        return HazardAggregateResponse(
            tick=snap.tick,
            fireCount=len(snap.fires),
            smokeCount=len(snap.smoke),
            heatCellCount=len(snap.heatCells),
            gasCloudCount=len(snap.gasClouds),
            maxTemperatureC=max((h.temperatureC for h in snap.heatCells), default=0.0),
            maxCoPpm=max((g.coPpm for g in snap.gasClouds), default=0.0),
            fires=snap.fires,
            heatCells=snap.heatCells,
            smoke=snap.smoke,
            gasClouds=snap.gasClouds,
        )

    def get_fire(self, fire_id: int) -> FireHazardCell:
        for fire in self.latest_snapshot().fires:
            if fire.id == fire_id:
                return fire
        raise ResourceNotFoundError(f"Fire hazard id={fire_id} not found")

    def list_victims(
        self,
        *,
        floor_id: int | None = None,
        bucket: str | None = None,
        trapped: bool | None = None,
    ) -> list[OccupantState]:
        items = self.latest_snapshot().occupants
        if floor_id is not None:
            items = [o for o in items if o.floorId == floor_id]
        if bucket is not None:
            items = [o for o in items if o.bucket == bucket]
        if trapped is not None:
            items = [o for o in items if o.trapped is trapped]
        return items

    def get_victim(self, victim_id: int) -> OccupantState:
        for occ in self.latest_snapshot().occupants:
            if occ.id == victim_id:
                return occ
        raise ResourceNotFoundError(f"Victim/occupant id={victim_id} not found")

    def list_robots(self, *, floor_id: int | None = None) -> list[RobotState]:
        if floor_id is not None:
            return [r for r in self._robots if r.floorId == floor_id]
        return list(self._robots)

    def get_robot(self, robot_id: int) -> RobotState:
        for robot in self._robots:
            if robot.id == robot_id:
                return robot
        raise ResourceNotFoundError(f"Robot id={robot_id} not found")

    def update_robot(self, robot_id: int, patch: RobotStateUpdateRequest) -> RobotState:
        for idx, robot in enumerate(self._robots):
            if robot.id == robot_id:
                estop = patch.estopEngaged if patch.estopEngaged is not None else robot.estopEngaged
                op_state = (
                    patch.operationalState
                    if patch.operationalState is not None
                    else robot.operationalState
                )
                if estop:
                    op_state = "EmergencyStop"
                power_kw = 0.0 if op_state in ("EmergencyStop", "Paused", "Fault") else 2.2
                updated = robot.model_copy(
                    update={
                        "estopEngaged": estop,
                        "operationalState": op_state,
                        "powerDrawKw": power_kw,
                    }
                )
                self._robots[idx] = updated
                return updated
        raise ResourceNotFoundError(f"Robot id={robot_id} not found")

    def list_firefighters(
        self,
        *,
        floor_id: int | None = None,
        state: str | None = None,
    ) -> list[FirefighterState]:
        items = self.latest_snapshot().firefighters
        if floor_id is not None:
            items = [f for f in items if f.floorId == floor_id]
        if state is not None:
            items = [f for f in items if f.state == state]
        return items

    def get_firefighter(self, firefighter_id: int) -> FirefighterState:
        for ff in self.latest_snapshot().firefighters:
            if ff.id == firefighter_id:
                return ff
        raise ResourceNotFoundError(f"Firefighter id={firefighter_id} not found")

    # ---------------- Camera, Replay & Timeline ----------------

    def get_camera(self) -> CameraState:
        return self._camera

    def update_camera(self, patch: CameraUpdateRequest) -> CameraState:
        if patch.selectedFloorId is not None:
            self.get_floor(patch.selectedFloorId)
        if patch.selectedRoomId is not None:
            self.get_room(patch.selectedRoomId)
        updates = patch.model_dump(exclude_none=True)
        updates["updatedAtUtc"] = datetime.now(tz=UTC)
        self._camera = self._camera.model_copy(update=updates)
        return self._camera

    def reset_camera(self) -> CameraState:
        self._camera = CameraState(
            preset="Isometric",
            selectedFloorId=2,
            selectedRoomId=201,
            selectedFirefighterId=None,
            floorIsolationOnly=False,
            fovDeg=44.0,
            updatedAtUtc=datetime.now(tz=UTC),
        )
        return self._camera

    def get_replay_state(self) -> ReplayState:
        return ReplayState(
            replayMode=self._replay_mode,
            playing=self._replay_playing,
            currentTick=self._current_tick,
            totalTicks=len(self._frames),
            playbackSpeed=self._playback_speed,
            bookmarksCount=len(self._bookmarks),
        )

    def apply_replay_control(self, req: ReplayControlRequest) -> ReplayState:
        if req.action == "play":
            self._replay_mode = True
            self._replay_playing = True
        elif req.action == "pause":
            self._replay_playing = False
        elif req.action == "seek":
            if req.tick is None:
                raise BadRequestGatewayError("Action 'seek' requires 'tick'")
            if req.tick < 0 or req.tick >= len(self._frames):
                raise BadRequestGatewayError(
                    f"Target tick {req.tick} out of bounds (0..{len(self._frames) - 1})"
                )
            self._replay_mode = True
            self._current_tick = req.tick
        elif req.action == "step":
            delta = req.stepDelta if req.stepDelta is not None else 1
            nxt = self._current_tick + delta
            if nxt < 0 or nxt >= len(self._frames):
                raise BadRequestGatewayError(
                    f"Step target tick {nxt} out of bounds (0..{len(self._frames) - 1})"
                )
            self._replay_mode = True
            self._current_tick = nxt
        elif req.action == "set_speed":
            if req.playbackSpeed is None:
                raise BadRequestGatewayError("Action 'set_speed' requires 'playbackSpeed'")
            self._playback_speed = req.playbackSpeed
        elif req.action == "reset":
            self._replay_mode = False
            self._replay_playing = False
            self._playback_speed = 1.0
            self._current_tick = 12
        return self.get_replay_state()

    def list_bookmarks(self) -> list[BlackBoxBookmark]:
        return list(self._bookmarks)

    def add_bookmark(self, req: BookmarkCreateRequest) -> BlackBoxBookmark:
        if req.tick >= len(self._frames):
            raise BadRequestGatewayError(f"Bookmark tick {req.tick} exceeds archive length")
        item = BlackBoxBookmark(
            id=f"bm-{req.tick}-{len(self._bookmarks) + 1}",
            tick=req.tick,
            label=req.label,
            createdAtMs=int(time.time() * 1000),
        )
        self._bookmarks.append(item)
        return item

    def list_timeline(
        self,
        *,
        category: str | None = None,
        severity: str | None = None,
        offset: int = 0,
        limit: int = 50,
    ) -> list[MissionTimelineEvent]:
        events = self.latest_snapshot().timeline
        if category is not None:
            events = [e for e in events if e.category == category]
        if severity is not None:
            events = [e for e in events if e.severity == severity]
        return events[offset : offset + limit]

    # ---------------- Simulation, Configuration & Telemetry ----------------

    def get_simulation_status(self) -> SimulationControlStatus:
        return SimulationControlStatus(
            running=self._simulation_running,
            sourceMode="ReplayArchive" if self._replay_mode else "FastApiGateway",
            currentTick=self._current_tick,
            totalTicks=len(self._frames),
            tickRateHz=self._telemetry_rate_hz,
            incidentId=self._incident_id,
        )

    def step_simulation(self, steps: int = 1) -> SimulationControlStatus:
        if self._replay_mode:
            raise ConflictGatewayError(
                "Cannot step live simulation while Replay Mode is active; reset replay first"
            )
        self._current_tick = min(len(self._frames) - 1, self._current_tick + steps)
        return self.get_simulation_status()

    def reset_simulation(self) -> SimulationControlStatus:
        self._replay_mode = False
        self._replay_playing = False
        self._simulation_running = False
        self._current_tick = 0
        return self.get_simulation_status()

    def set_simulation_mode(
        self,
        *,
        running: bool | None = None,
        tick_rate_hz: float | None = None,
    ) -> SimulationControlStatus:
        if running is True and self._replay_mode:
            raise ConflictGatewayError("Cannot resume live simulation while Replay Mode is active")
        if running is not None:
            self._simulation_running = running
        if tick_rate_hz is not None:
            self._telemetry_rate_hz = tick_rate_hz
        return self.get_simulation_status()

    def get_configuration(self) -> GatewayRuntimeConfigResponse:
        return GatewayRuntimeConfigResponse(
            env=self._settings.env,
            siteName=self._site_name,
            apiV1Prefix=self._settings.api_v1_prefix,
            logLevel=self._settings.log_level,
            logFormat=self._settings.log_format,
            docsEnabled=self._settings.docs_enabled,
            telemetryRateHz=self._telemetry_rate_hz,
            corsOrigins=list(self._settings.cors_origins),
        )

    def update_configuration(
        self, patch: GatewayRuntimeConfigUpdate
    ) -> GatewayRuntimeConfigResponse:
        if patch.siteName is not None:
            self._site_name = patch.siteName
            self._building = self._building.model_copy(update={"siteName": self._site_name})
        if patch.telemetryRateHz is not None:
            self._telemetry_rate_hz = patch.telemetryRateHz
        return self.get_configuration()

    def get_statistics(self) -> StatisticsSummary:
        snap = self.latest_snapshot()
        return StatisticsSummary(
            tick=snap.tick,
            incidentId=snap.incidentId,
            totalFloors=len(snap.building.floors),
            totalRooms=len(snap.building.rooms),
            activeFires=len(snap.fires),
            trappedVictims=sum(1 for o in snap.occupants if o.trapped),
            totalVictims=len(snap.occupants),
            activeFirefighters=len(snap.firefighters),
            activeMissions=sum(1 for m in snap.missions if m.status in ("Executing", "Assigned")),
            completedMissions=sum(1 for m in snap.missions if m.status == "Completed"),
            healthySensors=sum(1 for s in snap.sensors if s.health == "Healthy"),
            degradedOrOfflineSensors=sum(1 for s in snap.sensors if s.health != "Healthy"),
            runningRobots=sum(1 for r in self._robots if r.operationalState == "Running"),
            estopRobots=sum(1 for r in self._robots if r.estopEngaged),
        )

    def get_metrics(self) -> MetricsSnapshotResponse:
        snap = self.latest_snapshot()
        return MetricsSnapshotResponse(
            tick=snap.tick,
            pipelineMetrics=snap.metrics,
            gatewayUptimeSeconds=round(max(0.0, time.monotonic() - self._started_monotonic), 3),
            totalRestRequestsServed=self._requests_served,
            archiveFramesAvailable=len(self._frames),
            advisoryCount=len(snap.recommendations),
        )

    def get_system_status(self, *, registered_services: list[str]) -> SystemStatusResponse:
        snap = self.latest_snapshot()
        return SystemStatusResponse(
            serviceId="firevision-gateway",
            status="operational" if self._state == "running" else "degraded",
            environment=self._settings.env,
            siteName=self._site_name,
            simulationRunning=self._simulation_running,
            replayMode=self._replay_mode,
            currentTick=snap.tick,
            feedStatus=snap.feedStatus,
            registeredServices=registered_services,
            uptimeSeconds=round(max(0.0, time.monotonic() - self._started_monotonic), 3),
        )
