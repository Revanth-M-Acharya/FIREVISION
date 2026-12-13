"""Strongly typed Pydantic v2 domain models and REST request/response schemas."""

from __future__ import annotations

from datetime import datetime
from typing import Literal

from pydantic import BaseModel, ConfigDict, Field

FloorKind = Literal["Basement", "Ground", "Standard", "Mechanical", "Roof"]
SensorKind = Literal["Smoke", "ThermalCamera", "Gas", "Radar", "Camera"]
SensorHealth = Literal["Healthy", "Degraded", "Offline", "Conflicting"]
VictimBucket = Literal[
    "Critical",
    "Trapped",
    "Missing",
    "High",
    "Medium",
    "Low",
    "AlreadySafe",
    "AlreadyRescued",
]
FirefighterStateKind = Literal[
    "Standby",
    "EnRoute",
    "InteriorAttack",
    "SearchAndRescue",
    "RITStandby",
    "EmergencyMayday",
    "Exiting",
]
RouteVisualKind = Literal["Safe", "Caution", "Blocked", "Mission"]
MissionKind = Literal[
    "Search",
    "Rescue",
    "Suppression",
    "Evacuation",
    "Medical",
    "Containment",
    "Isolation",
    "Recon",
    "Monitor",
]
MissionStatus = Literal[
    "Created",
    "Queued",
    "Assigned",
    "Accepted",
    "Executing",
    "Waiting",
    "Paused",
    "Blocked",
    "Replanned",
    "Completed",
    "Cancelled",
    "Failed",
    "TimedOut",
]
MissionPriority = Literal[
    "Routine",
    "Low",
    "Medium",
    "High",
    "Critical",
    "ImmediateLifeSafety",
]
SourceMode = Literal["MockSimulation", "FastApiGateway", "ReplayArchive"]
FeedStatus = Literal["Nominal", "Stale", "Degraded", "Disconnected"]
CameraPreset = Literal[
    "Isometric",
    "Top",
    "Perspective",
    "Orthographic",
    "FreeOrbit",
    "FreeFly",
    "AutoFollow",
    "VehicleFollow",
    "FloorIsolation",
    "RoomFocus",
    "MissionFocus",
    "IncidentFocus",
    "DroneView",
    "InteriorWalkthrough",
    "GuidedTour",
]
RobotKind = Literal["ArticulatedArm", "AutonomousAGV", "InspectionDrone"]
RobotOperationalState = Literal["Running", "Paused", "Standby", "EmergencyStop", "Fault"]
ReplayAction = Literal["play", "pause", "seek", "step", "reset", "set_speed"]


class Point2D(BaseModel):
    x: float
    y: float


class Point3D(BaseModel):
    x: float
    y: float
    z: float


class FootprintRect(BaseModel):
    x: float
    y: float
    widthM: float
    heightM: float


class FloorModel(BaseModel):
    id: int
    orderIndex: int
    label: str
    kind: FloorKind
    elevationM: float
    heightM: float
    footprint: FootprintRect


class ZoneModel(BaseModel):
    id: int
    floorId: int
    name: str
    classification: str
    boundary: list[Point2D]
    isolated: bool
    hazardScore: float
    memberRooms: list[int]


class RoomModel(BaseModel):
    id: int
    floorId: int
    zoneId: int
    label: str
    type: str
    ceilingHeightM: float
    boundary: list[Point2D]
    hasWindow: bool | None = None


class DoorModel(BaseModel):
    id: int
    floorId: int
    position: Point3D
    widthM: float
    heightM: float
    rotationY: float
    open: bool
    fireRated: bool


class WindowModel(BaseModel):
    id: int
    floorId: int
    position: Point3D
    widthM: float
    heightM: float
    rotationY: float
    breached: bool


class CorridorModel(BaseModel):
    id: int
    floorId: int
    label: str
    widthM: float
    start: Point3D
    end: Point3D


class StaircaseModel(BaseModel):
    id: int
    label: str
    widthM: float
    position: Point2D
    enclosed: bool
    connectedFloors: list[int]


class ElevatorModel(BaseModel):
    id: int
    label: str
    cabWidthM: float
    cabHeightM: float
    position: Point2D
    firefighterServiceCapable: bool
    servedFloors: list[int]


class ExitModel(BaseModel):
    id: int
    floorId: int
    label: str
    position: Point3D
    widthM: float
    blocked: bool


class BuildingModel(BaseModel):
    schemaVersion: str
    id: int
    name: str
    classification: str
    siteName: str
    provenanceKind: Literal["SyntheticDemo", "GatewayLive"]
    floors: list[FloorModel]
    zones: list[ZoneModel]
    rooms: list[RoomModel]
    doors: list[DoorModel]
    windows: list[WindowModel]
    corridors: list[CorridorModel]
    staircases: list[StaircaseModel]
    elevators: list[ElevatorModel]
    exits: list[ExitModel]


class SensorState(BaseModel):
    id: int
    label: str
    kind: SensorKind
    floorId: int
    roomId: int
    position: Point3D
    value: float
    unit: str
    health: SensorHealth
    confidence: float = Field(ge=0.0, le=1.0)
    updatedAtMs: int


class FireHazardCell(BaseModel):
    id: int
    floorId: int
    roomId: int
    position: Point3D
    intensity: float = Field(ge=0.0, le=1.0)
    heatReleaseKw: float = Field(ge=0.0)
    radiusM: float = Field(gt=0.0)


class SmokePlume(BaseModel):
    id: int
    floorId: int
    roomId: int
    position: Point3D
    opacity: float = Field(ge=0.0, le=1.0)
    heightM: float = Field(gt=0.0)
    radiusM: float = Field(gt=0.0)


class HeatCell(BaseModel):
    id: int
    floorId: int
    roomId: int
    center: Point3D
    widthM: float
    depthM: float
    temperatureC: float
    normalizedHeat: float = Field(ge=0.0, le=1.0)


class GasCloud(BaseModel):
    id: int
    floorId: int
    roomId: int
    position: Point3D
    coPpm: float = Field(ge=0.0)
    density: float = Field(ge=0.0, le=1.0)
    radiusM: float = Field(gt=0.0)


class OccupantState(BaseModel):
    id: int
    label: str
    floorId: int
    roomId: int
    position: Point3D
    bucket: VictimBucket
    priorityScore: float = Field(ge=0.0)
    survivability: float = Field(ge=0.0, le=1.0)
    dangerIndex: float = Field(ge=0.0, le=1.0)
    trapped: bool


class FirefighterState(BaseModel):
    id: int
    callsign: str
    floorId: int
    roomId: int
    position: Point3D
    state: FirefighterStateKind
    scbaPressureBar: float = Field(ge=0.0)
    scbaRemainingS: int = Field(ge=0)
    heartRateBpm: int = Field(ge=30, le=240)
    missionId: int | None = None
    acknowledged: bool


class SafeRoute(BaseModel):
    id: int
    label: str
    missionId: int | None = None
    floorId: int
    kind: RouteVisualKind
    waypoints: list[Point3D]
    totalDistanceM: float = Field(ge=0.0)
    estimatedTimeS: float = Field(ge=0.0)
    maxHazard: float = Field(ge=0.0)


class MissionItem(BaseModel):
    id: int
    parentMissionId: int | None = None
    childMissionIds: list[int]
    kind: MissionKind
    priority: MissionPriority
    status: MissionStatus
    title: str
    floorId: int
    roomId: int
    assigneeCallsign: str | None = None
    routeId: int | None = None
    progressRatio: float = Field(ge=0.0, le=1.0)
    confidence: float = Field(ge=0.0, le=1.0)
    reason: str
    evidence: list[str]
    updatedAtMs: int


class MissionAssignmentRecord(BaseModel):
    id: int
    missionId: int
    primaryCallsign: str
    backupCallsigns: list[str]
    ritCallsign: str | None = None
    workloadScore: float
    scbaMarginS: int


class CommandRecommendation(BaseModel):
    id: int
    kind: str
    title: str
    reason: str
    floorId: int
    roomId: int
    priority: MissionPriority
    confidence: float = Field(ge=0.0, le=1.0)
    evidence: list[str]
    advisoryOnly: Literal[True] = True
    operatorDecision: Literal["Pending", "Approved", "Held", "Dismissed"]
    operatorReason: str | None = None


class MissionTimelineEvent(BaseModel):
    sequence: int
    tick: int
    timestampMs: int
    category: Literal["Mission", "Hazard", "Sensor", "Responder", "Replay", "Operator"]
    missionId: int | None = None
    severity: Literal["Info", "Warning", "Critical"]
    summary: str
    source: str
    bsmVersion: int
    graphVersion: int


class SnapshotVersions(BaseModel):
    contractVersion: str
    bsmVersion: int
    graphVersion: int
    missionVersion: int
    snapshotVersion: int


class PerformanceMetrics(BaseModel):
    missionGenerationMs: float
    incrementalReplanMs: float
    recommendationMs: float
    victimCount: int
    responderCount: int
    missionCount: int


class DigitalTwinSnapshot(BaseModel):
    """Canonical Digital Twin snapshot matching frontend/src/types/snapshot.ts."""

    incidentId: str
    simulated: Literal[True] = True
    sourceMode: SourceMode
    tick: int = Field(ge=0)
    timestampMs: int = Field(ge=0)
    feedAgeMs: int = Field(ge=0)
    feedStatus: FeedStatus
    versions: SnapshotVersions
    building: BuildingModel
    sensors: list[SensorState]
    fires: list[FireHazardCell]
    smoke: list[SmokePlume]
    heatCells: list[HeatCell]
    gasClouds: list[GasCloud]
    occupants: list[OccupantState]
    firefighters: list[FirefighterState]
    routes: list[SafeRoute]
    missions: list[MissionItem]
    assignments: list[MissionAssignmentRecord]
    recommendations: list[CommandRecommendation]
    timeline: list[MissionTimelineEvent]
    metrics: PerformanceMetrics
    checksumFnv1a: str = Field(min_length=8)


class RobotState(BaseModel):
    """Industrial robot cell or Autonomous AGV unit inside AMC-01."""

    id: int
    code: str
    name: str
    kind: RobotKind
    department: str
    floorId: int
    roomId: int
    position: Point3D
    operationalState: RobotOperationalState
    estopEngaged: bool
    temperatureC: float
    powerDrawKw: float = Field(ge=0.0)


class RobotStateUpdateRequest(BaseModel):
    operationalState: RobotOperationalState | None = None
    estopEngaged: bool | None = None


class CameraState(BaseModel):
    preset: CameraPreset
    selectedFloorId: int = Field(ge=1)
    selectedRoomId: int | None = None
    selectedFirefighterId: int | None = None
    floorIsolationOnly: bool = False
    fovDeg: float = Field(default=44.0, ge=15.0, le=110.0)
    updatedAtUtc: datetime


class CameraUpdateRequest(BaseModel):
    preset: CameraPreset | None = None
    selectedFloorId: int | None = Field(default=None, ge=1)
    selectedRoomId: int | None = None
    selectedFirefighterId: int | None = None
    floorIsolationOnly: bool | None = None
    fovDeg: float | None = Field(default=None, ge=15.0, le=110.0)


class BlackBoxBookmark(BaseModel):
    id: str
    tick: int = Field(ge=0)
    label: str = Field(min_length=1, max_length=120)
    createdAtMs: int


class BookmarkCreateRequest(BaseModel):
    tick: int = Field(ge=0)
    label: str = Field(min_length=1, max_length=120)


class ReplayState(BaseModel):
    replayMode: bool
    playing: bool
    currentTick: int = Field(ge=0)
    totalTicks: int = Field(ge=1)
    playbackSpeed: float = Field(gt=0.0, le=16.0)
    bookmarksCount: int = Field(ge=0)


class ReplayControlRequest(BaseModel):
    action: ReplayAction
    tick: int | None = Field(default=None, ge=0)
    stepDelta: int | None = None
    playbackSpeed: float | None = Field(default=None, gt=0.0, le=16.0)


class SimulationControlStatus(BaseModel):
    running: bool
    sourceMode: SourceMode
    currentTick: int = Field(ge=0)
    totalTicks: int = Field(ge=1)
    tickRateHz: float = Field(gt=0.0, le=60.0)
    incidentId: str
    simulatedOnly: Literal[True] = True


class SimulationStepRequest(BaseModel):
    steps: int = Field(default=1, ge=1, le=50)


class SimulationModeRequest(BaseModel):
    running: bool | None = None
    tickRateHz: float | None = Field(default=None, gt=0.0, le=60.0)


class GatewayRuntimeConfigResponse(BaseModel):
    model_config = ConfigDict(from_attributes=True)

    env: str
    siteName: str
    apiV1Prefix: str
    logLevel: str
    logFormat: str
    docsEnabled: bool
    telemetryRateHz: float
    corsOrigins: list[str]
    advisoryReadOnly: Literal[True] = True


class GatewayRuntimeConfigUpdate(BaseModel):
    siteName: str | None = Field(default=None, min_length=2, max_length=80)
    telemetryRateHz: float | None = Field(default=None, gt=0.0, le=60.0)


class FacilitySummary(BaseModel):
    id: int
    name: str
    siteName: str
    classification: str
    provenanceKind: Literal["SyntheticDemo", "GatewayLive"]
    floorCount: int
    roomCount: int
    zoneCount: int
    staircaseCount: int
    elevatorCount: int
    exitCount: int


class HazardAggregateResponse(BaseModel):
    tick: int
    fireCount: int
    smokeCount: int
    heatCellCount: int
    gasCloudCount: int
    maxTemperatureC: float
    maxCoPpm: float
    fires: list[FireHazardCell]
    heatCells: list[HeatCell]
    smoke: list[SmokePlume]
    gasClouds: list[GasCloud]


class StatisticsSummary(BaseModel):
    tick: int
    incidentId: str
    totalFloors: int
    totalRooms: int
    activeFires: int
    trappedVictims: int
    totalVictims: int
    activeFirefighters: int
    activeMissions: int
    completedMissions: int
    healthySensors: int
    degradedOrOfflineSensors: int
    runningRobots: int
    estopRobots: int


class MetricsSnapshotResponse(BaseModel):
    tick: int
    pipelineMetrics: PerformanceMetrics
    gatewayUptimeSeconds: float
    totalRestRequestsServed: int
    archiveFramesAvailable: int
    advisoryCount: int


class SystemStatusResponse(BaseModel):
    serviceId: str
    status: Literal["operational", "degraded"]
    environment: str
    siteName: str
    simulationRunning: bool
    replayMode: bool
    currentTick: int
    feedStatus: FeedStatus
    registeredServices: list[str]
    uptimeSeconds: float
