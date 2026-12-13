export interface Point2D {
  readonly x: number;
  readonly y: number;
}

export interface Point3D {
  readonly x: number;
  readonly y: number;
  readonly z: number;
}

export type FloorKind = 'Basement' | 'Ground' | 'Standard' | 'Mechanical' | 'Roof';

export interface FloorModel {
  readonly id: number;
  readonly orderIndex: number;
  readonly label: string;
  readonly kind: FloorKind;
  readonly elevationM: number;
  readonly heightM: number;
  readonly footprint: {
    readonly x: number;
    readonly y: number;
    readonly widthM: number;
    readonly heightM: number;
  };
}

export interface ZoneModel {
  readonly id: number;
  readonly floorId: number;
  readonly name: string;
  readonly classification: string;
  readonly boundary: readonly Point2D[];
  readonly isolated: boolean;
  readonly hazardScore: number;
  readonly memberRooms: readonly number[];
}

export interface RoomModel {
  readonly id: number;
  readonly floorId: number;
  readonly zoneId: number;
  readonly label: string;
  readonly type: string;
  readonly ceilingHeightM: number;
  readonly boundary: readonly Point2D[];
  readonly hasWindow?: boolean;
}

export interface DoorModel {
  readonly id: number;
  readonly floorId: number;
  readonly position: Point3D;
  readonly widthM: number;
  readonly heightM: number;
  readonly rotationY: number;
  readonly open: boolean;
  readonly fireRated: boolean;
}

export interface WindowModel {
  readonly id: number;
  readonly floorId: number;
  readonly position: Point3D;
  readonly widthM: number;
  readonly heightM: number;
  readonly rotationY: number;
  readonly breached: boolean;
}

export interface CorridorModel {
  readonly id: number;
  readonly floorId: number;
  readonly label: string;
  readonly widthM: number;
  readonly start: Point3D;
  readonly end: Point3D;
}

export interface StaircaseModel {
  readonly id: number;
  readonly label: string;
  readonly widthM: number;
  readonly position: Point2D;
  readonly enclosed: boolean;
  readonly connectedFloors: readonly number[];
}

export interface ElevatorModel {
  readonly id: number;
  readonly label: string;
  readonly cabWidthM: number;
  readonly cabHeightM: number;
  readonly position: Point2D;
  readonly firefighterServiceCapable: boolean;
  readonly servedFloors: readonly number[];
}

export interface ExitModel {
  readonly id: number;
  readonly floorId: number;
  readonly label: string;
  readonly position: Point3D;
  readonly widthM: number;
  readonly blocked: boolean;
}

export interface BuildingModel {
  readonly schemaVersion: string;
  readonly id: number;
  readonly name: string;
  readonly classification: string;
  readonly siteName: string;
  readonly provenanceKind: 'SyntheticDemo' | 'GatewayLive';
  readonly floors: readonly FloorModel[];
  readonly zones: readonly ZoneModel[];
  readonly rooms: readonly RoomModel[];
  readonly doors: readonly DoorModel[];
  readonly windows: readonly WindowModel[];
  readonly corridors: readonly CorridorModel[];
  readonly staircases: readonly StaircaseModel[];
  readonly elevators: readonly ElevatorModel[];
  readonly exits: readonly ExitModel[];
}

export type SensorKind = 'Smoke' | 'ThermalCamera' | 'Gas' | 'Radar' | 'Camera';
export type SensorHealth = 'Healthy' | 'Degraded' | 'Offline' | 'Conflicting';

export interface SensorState {
  readonly id: number;
  readonly label: string;
  readonly kind: SensorKind;
  readonly floorId: number;
  readonly roomId: number;
  readonly position: Point3D;
  readonly value: number;
  readonly unit: string;
  readonly health: SensorHealth;
  readonly confidence: number;
  readonly updatedAtMs: number;
}

export interface FireHazardCell {
  readonly id: number;
  readonly floorId: number;
  readonly roomId: number;
  readonly position: Point3D;
  readonly intensity: number;
  readonly heatReleaseKw: number;
  readonly radiusM: number;
}

export interface SmokePlume {
  readonly id: number;
  readonly floorId: number;
  readonly roomId: number;
  readonly position: Point3D;
  readonly opacity: number;
  readonly heightM: number;
  readonly radiusM: number;
}

export interface HeatCell {
  readonly id: number;
  readonly floorId: number;
  readonly roomId: number;
  readonly center: Point3D;
  readonly widthM: number;
  readonly depthM: number;
  readonly temperatureC: number;
  readonly normalizedHeat: number;
}

export interface GasCloud {
  readonly id: number;
  readonly floorId: number;
  readonly roomId: number;
  readonly position: Point3D;
  readonly coPpm: number;
  readonly density: number;
  readonly radiusM: number;
}

export type VictimBucket =
  | 'Critical'
  | 'Trapped'
  | 'Missing'
  | 'High'
  | 'Medium'
  | 'Low'
  | 'AlreadySafe'
  | 'AlreadyRescued';

export interface OccupantState {
  readonly id: number;
  readonly label: string;
  readonly floorId: number;
  readonly roomId: number;
  readonly position: Point3D;
  readonly bucket: VictimBucket;
  readonly priorityScore: number;
  readonly survivability: number;
  readonly dangerIndex: number;
  readonly trapped: boolean;
}

export type FirefighterStateKind =
  | 'Standby'
  | 'EnRoute'
  | 'InteriorAttack'
  | 'SearchAndRescue'
  | 'RITStandby'
  | 'EmergencyMayday'
  | 'Exiting';

export interface FirefighterState {
  readonly id: number;
  readonly callsign: string;
  readonly floorId: number;
  readonly roomId: number;
  readonly position: Point3D;
  readonly state: FirefighterStateKind;
  readonly scbaPressureBar: number;
  readonly scbaRemainingS: number;
  readonly heartRateBpm: number;
  readonly missionId: number | null;
  readonly acknowledged: boolean;
}

export type RouteVisualKind = 'Safe' | 'Caution' | 'Blocked' | 'Mission';

export interface SafeRoute {
  readonly id: number;
  readonly label: string;
  readonly missionId: number | null;
  readonly floorId: number;
  readonly kind: RouteVisualKind;
  readonly waypoints: readonly Point3D[];
  readonly totalDistanceM: number;
  readonly estimatedTimeS: number;
  readonly maxHazard: number;
}

export type MissionKind =
  | 'Search'
  | 'Rescue'
  | 'Suppression'
  | 'Evacuation'
  | 'Medical'
  | 'Containment'
  | 'Isolation'
  | 'Recon'
  | 'Monitor';

export type MissionStatus =
  | 'Created'
  | 'Queued'
  | 'Assigned'
  | 'Accepted'
  | 'Executing'
  | 'Waiting'
  | 'Paused'
  | 'Blocked'
  | 'Replanned'
  | 'Completed'
  | 'Cancelled'
  | 'Failed'
  | 'TimedOut';

export type MissionPriority =
  | 'Routine'
  | 'Low'
  | 'Medium'
  | 'High'
  | 'Critical'
  | 'ImmediateLifeSafety';

export interface MissionItem {
  readonly id: number;
  readonly parentMissionId: number | null;
  readonly childMissionIds: readonly number[];
  readonly kind: MissionKind;
  readonly priority: MissionPriority;
  readonly status: MissionStatus;
  readonly title: string;
  readonly floorId: number;
  readonly roomId: number;
  readonly assigneeCallsign: string | null;
  readonly routeId: number | null;
  readonly progressRatio: number;
  readonly confidence: number;
  readonly reason: string;
  readonly evidence: readonly string[];
  readonly updatedAtMs: number;
}

export interface MissionAssignmentRecord {
  readonly id: number;
  readonly missionId: number;
  readonly primaryCallsign: string;
  readonly backupCallsigns: readonly string[];
  readonly ritCallsign: string | null;
  readonly workloadScore: number;
  readonly scbaMarginS: number;
}

export interface CommandRecommendation {
  readonly id: number;
  readonly kind: string;
  readonly title: string;
  readonly reason: string;
  readonly floorId: number;
  readonly roomId: number;
  readonly priority: MissionPriority;
  readonly confidence: number;
  readonly evidence: readonly string[];
  readonly advisoryOnly: true;
  readonly operatorDecision: 'Pending' | 'Approved' | 'Held' | 'Dismissed';
  readonly operatorReason?: string;
}

export interface MissionTimelineEvent {
  readonly sequence: number;
  readonly tick: number;
  readonly timestampMs: number;
  readonly category: 'Mission' | 'Hazard' | 'Sensor' | 'Responder' | 'Replay' | 'Operator';
  readonly missionId: number | null;
  readonly severity: 'Info' | 'Warning' | 'Critical';
  readonly summary: string;
  readonly source: string;
  readonly bsmVersion: number;
  readonly graphVersion: number;
}

export interface SnapshotVersions {
  readonly contractVersion: string;
  readonly bsmVersion: number;
  readonly graphVersion: number;
  readonly missionVersion: number;
  readonly snapshotVersion: number;
}

export interface PerformanceMetrics {
  readonly missionGenerationMs: number;
  readonly incrementalReplanMs: number;
  readonly recommendationMs: number;
  readonly victimCount: number;
  readonly responderCount: number;
  readonly missionCount: number;
}

export interface DigitalTwinSnapshot {
  readonly incidentId: string;
  readonly simulated: true;
  readonly sourceMode: 'MockSimulation' | 'FastApiGateway' | 'ReplayArchive';
  readonly tick: number;
  readonly timestampMs: number;
  readonly feedAgeMs: number;
  readonly feedStatus: 'Nominal' | 'Stale' | 'Degraded' | 'Disconnected';
  readonly versions: SnapshotVersions;
  readonly building: BuildingModel;
  readonly sensors: readonly SensorState[];
  readonly fires: readonly FireHazardCell[];
  readonly smoke: readonly SmokePlume[];
  readonly heatCells: readonly HeatCell[];
  readonly gasClouds: readonly GasCloud[];
  readonly occupants: readonly OccupantState[];
  readonly firefighters: readonly FirefighterState[];
  readonly routes: readonly SafeRoute[];
  readonly missions: readonly MissionItem[];
  readonly assignments: readonly MissionAssignmentRecord[];
  readonly recommendations: readonly CommandRecommendation[];
  readonly timeline: readonly MissionTimelineEvent[];
  readonly metrics: PerformanceMetrics;
  readonly checksumFnv1a: string;
}

export interface BlackBoxBookmark {
  readonly id: string;
  readonly tick: number;
  readonly label: string;
  readonly createdAtMs: number;
}

export type CameraPreset =
  | 'Isometric'
  | 'Top'
  | 'Perspective'
  | 'Orthographic'
  | 'FreeOrbit'
  | 'FreeFly'
  | 'AutoFollow'
  | 'VehicleFollow'
  | 'FloorIsolation'
  | 'RoomFocus'
  | 'MissionFocus'
  | 'IncidentFocus'
  | 'DroneView'
  | 'InteriorWalkthrough'
  | 'GuidedTour';

export interface HoverObjectMetadata {
  readonly label: string;
  readonly category: string;
  readonly detail: string;
  readonly status?: string;
}

export interface LayerVisibility {
  readonly building: boolean;
  readonly zones: boolean;
  readonly fire: boolean;
  readonly smoke: boolean;
  readonly heatMap: boolean;
  readonly gas: boolean;
  readonly occupants: boolean;
  readonly firefighters: boolean;
  readonly sensors: boolean;
  readonly routes: boolean;
}
