import type { ScenarioDefinition } from '../../director/ScenarioCatalog';
import type { DigitalTwinSnapshot } from '../../types/snapshot';
import { formatDurationSeconds } from '../../utils/formatters';

export type QnxSensorChannelKind =
  | 'Smoke Sensor'
  | 'Gas Sensor'
  | 'Temperature'
  | 'Pressure'
  | 'Door Sensor'
  | 'Power Sensor'
  | 'Camera AI';

export interface QnxSensorTimelineEvent {
  readonly id: string;
  readonly sensorType: QnxSensorChannelKind;
  readonly timestampLabel: string;
  readonly elapsedS: number;
  readonly summary: string;
  readonly severity: 'INFO' | 'WARNING' | 'CRITICAL';
  readonly floorId: number;
  readonly roomId: number | null;
}

export function buildQnxSensorTimeline(
  scenario: ScenarioDefinition,
  chapterIndex: number,
  missionElapsedS: number,
  snapshot: DigitalTwinSnapshot
): readonly QnxSensorTimelineEvent[] {
  const ch = chapterIndex + 1;
  const originRoom =
    snapshot.building.rooms.find((r) => r.label.includes(scenario.originZone)) ??
    snapshot.building.rooms[0];
  const floorId = originRoom?.floorId ?? 2;
  const roomId = originRoom?.id ?? null;

  const events: QnxSensorTimelineEvent[] = [
    {
      id: 'st-temp-1',
      sensorType: 'Temperature',
      timestampLabel: formatDurationSeconds(Math.min(missionElapsedS, 8)),
      elapsedS: 8,
      summary: `Thermal gradient anomaly inside ${scenario.originZone}.`,
      severity: ch >= 2 ? 'WARNING' : 'INFO',
      floorId,
      roomId
    },
    {
      id: 'st-smoke-1',
      sensorType: 'Smoke Sensor',
      timestampLabel: formatDurationSeconds(Math.min(missionElapsedS, 18)),
      elapsedS: 18,
      summary: 'Optical smoke density threshold crossed.',
      severity: ch >= 3 ? 'CRITICAL' : 'INFO',
      floorId,
      roomId
    },
    {
      id: 'st-gas-1',
      sensorType: 'Gas Sensor',
      timestampLabel: formatDurationSeconds(Math.min(missionElapsedS, 24)),
      elapsedS: 24,
      summary: 'Elevated CO / VOC reading confirmed.',
      severity: ch >= 3 ? 'WARNING' : 'INFO',
      floorId,
      roomId
    },
    {
      id: 'st-press-1',
      sensorType: 'Pressure',
      timestampLabel: formatDurationSeconds(Math.min(missionElapsedS, 30)),
      elapsedS: 30,
      summary: 'Positive differential pressure spike logged.',
      severity: ch >= 4 ? 'WARNING' : 'INFO',
      floorId,
      roomId
    },
    {
      id: 'st-door-1',
      sensorType: 'Door Sensor',
      timestampLabel: formatDurationSeconds(Math.min(missionElapsedS, 38)),
      elapsedS: 38,
      summary: 'Fire-rated perimeter door interlock verified.',
      severity: 'INFO',
      floorId,
      roomId
    },
    {
      id: 'st-power-1',
      sensorType: 'Power Sensor',
      timestampLabel: formatDurationSeconds(Math.min(missionElapsedS, 44)),
      elapsedS: 44,
      summary: 'Local switchgear isolation status updated.',
      severity: ch >= 4 ? 'WARNING' : 'INFO',
      floorId,
      roomId
    },
    {
      id: 'st-cam-1',
      sensorType: 'Camera AI',
      timestampLabel: formatDurationSeconds(Math.min(missionElapsedS, 52)),
      elapsedS: 52,
      summary: 'Corridor occupancy & visibility vector tracked.',
      severity: ch >= 5 ? 'CRITICAL' : 'INFO',
      floorId,
      roomId
    }
  ];

  return events.filter((e) => e.elapsedS <= Math.max(10, missionElapsedS + 10));
}
