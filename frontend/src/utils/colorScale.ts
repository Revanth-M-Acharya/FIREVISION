import type {
  FirefighterStateKind,
  MissionPriority,
  RouteVisualKind,
  SensorHealth,
  VictimBucket
} from '../types/snapshot';

export function firefighterStateColor(state: FirefighterStateKind): string {
  switch (state) {
    case 'InteriorAttack':
    case 'EmergencyMayday':
      return '#E53935'; // Red
    case 'SearchAndRescue':
      return '#1976D2'; // Blue
    case 'RITStandby':
      return '#FFB300'; // Yellow
    case 'Exiting':
      return '#43A047'; // Green
    case 'Standby':
    case 'EnRoute':
      return '#00ACC1'; // Cyan
  }
}

export function victimBucketColor(bucket: VictimBucket): string {
  switch (bucket) {
    case 'Critical':
    case 'Trapped':
      return '#E53935';
    case 'Missing':
    case 'High':
      return '#FFB300';
    case 'Medium':
      return '#00ACC1';
    case 'Low':
      return '#1976D2';
    case 'AlreadySafe':
    case 'AlreadyRescued':
      return '#43A047';
  }
}

export function routeKindColor(kind: RouteVisualKind): string {
  switch (kind) {
    case 'Safe':
      return '#43A047';
    case 'Caution':
      return '#FFB300';
    case 'Blocked':
      return '#E53935';
    case 'Mission':
      return '#1976D2';
  }
}

export function priorityBadgeTone(
  priority: MissionPriority
): 'danger' | 'warning' | 'primary' | 'success' | 'muted' {
  switch (priority) {
    case 'ImmediateLifeSafety':
    case 'Critical':
      return 'danger';
    case 'High':
      return 'warning';
    case 'Medium':
      return 'primary';
    case 'Low':
    case 'Routine':
      return 'muted';
  }
}

export function sensorHealthColor(health: SensorHealth): string {
  switch (health) {
    case 'Healthy':
      return '#43A047';
    case 'Degraded':
    case 'Conflicting':
      return '#FFB300';
    case 'Offline':
      return '#E53935';
  }
}
