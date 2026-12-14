export type TacticalEntityKind =
  | 'Room'
  | 'Corridor'
  | 'Door'
  | 'Stair'
  | 'Elevator'
  | 'Exit'
  | 'Fire'
  | 'Smoke'
  | 'Gas'
  | 'Medical'
  | 'Robot'
  | 'Firefighter'
  | 'Civilian'
  | 'Police'
  | 'EMS'
  | 'Drone'
  | 'Sensor'
  | 'Valve'
  | 'HVAC'
  | 'Camera'
  | 'Extinguisher'
  | 'Hydrant'
  | 'Sprinkler'
  | 'RadioTower';

export type TacticalSeverity = 'nominal' | 'caution' | 'critical' | 'info';

export interface TacticalDetailRow {
  readonly label: string;
  readonly value: string;
}

export interface TacticalEntity {
  readonly id: string;
  readonly kind: TacticalEntityKind;
  readonly name: string;
  readonly code: string;
  readonly floorId: number;
  readonly x: number;
  readonly z: number;
  readonly status: string;
  readonly severity: TacticalSeverity;
  readonly roomId?: number;
  readonly radiusM?: number;
  readonly intensity?: number;
  readonly disabled?: boolean;
  readonly summary: string;
  readonly details: readonly TacticalDetailRow[];
}

export interface FloorNavigatorSummary {
  readonly floorId: number;
  readonly label: string;
  readonly kind: string;
  readonly elevationM: number;
  readonly hasIncident: boolean;
  readonly hasSelectedTeam: boolean;
  readonly hasSelectedRoom: boolean;
  readonly isRestricted: boolean;
  readonly isEvacuated: boolean;
  readonly cameraCount: number;
  readonly robotCount: number;
  readonly evacCount: number;
  readonly firefighterCount: number;
  readonly roomCount: number;
  readonly peakHazard: number;
}
