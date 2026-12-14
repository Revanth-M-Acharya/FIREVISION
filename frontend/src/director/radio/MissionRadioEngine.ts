import type { DigitalTwinSnapshot } from '../../types/snapshot';
import type { ScenarioDefinition } from '../ScenarioCatalog';
import {
  buildRadioNotifications,
  deriveRadioHealthStatus,
  mapRadioTransmissions,
  resolveHighestPriority
} from './RadioEventMapper';
import { RADIO_CHANNELS } from './ScenarioRadioScript';
import type { MissionRadioState, RadioChannelState } from './radioTypes';

export interface EvaluateMissionRadioInput {
  readonly scenario: ScenarioDefinition;
  readonly missionElapsedS: number;
  readonly snapshot: DigitalTwinSnapshot;
  readonly acknowledgedIds: ReadonlySet<string>;
  readonly readIds: ReadonlySet<string>;
}

/**
 * Pure deterministic MissionRadioEngine evaluator.
 * Strictly derives radio transmissions, channels, queue, notifications,
 * and link health from StoryClock + ScenarioCatalog + DigitalTwinSnapshot.
 */
export function evaluateMissionRadioState(input: EvaluateMissionRadioInput): MissionRadioState {
  const { delivered, queue } = mapRadioTransmissions(
    input.scenario,
    input.missionElapsedS,
    input.snapshot,
    input.acknowledgedIds,
    input.readIds
  );

  const activeTransmission = delivered.length > 0 ? delivered[delivered.length - 1]! : null;

  const channels: RadioChannelState[] = RADIO_CHANNELS.map((desc) => {
    const channelTxs = delivered.filter((t) => t.channel === desc.id);
    const latest = channelTxs.length > 0 ? channelTxs[channelTxs.length - 1]! : null;
    const unreadCount = channelTxs.filter((t) => t.status === 'Delivered').length;
    const isTxActive = activeTransmission?.channel === desc.id;
    const hasAlert = channelTxs.some(
      (t) =>
        (t.priority === 'CRITICAL' || t.priority === 'EMERGENCY') &&
        t.requiresAcknowledgement &&
        t.status !== 'Acknowledged'
    );

    return {
      id: desc.id,
      name: desc.name,
      colorHex: desc.colorHex,
      priority: desc.priority,
      currentSpeaker: latest ? latest.speaker : 'Standby',
      activeStatus: isTxActive ? 'TX ACTIVE' : hasAlert ? 'ALERT' : 'STANDBY',
      unreadCount,
      totalCount: channelTxs.length
    };
  });

  const notifications = buildRadioNotifications(delivered);
  const unreadCount = delivered.filter((t) => t.status === 'Delivered').length;
  const pendingAckCount = delivered.filter(
    (t) => t.requiresAcknowledgement && t.status !== 'Acknowledged'
  ).length;
  const highestPriority = resolveHighestPriority(delivered);
  const radioHealth = deriveRadioHealthStatus(input.snapshot);

  return {
    delivered,
    queue,
    activeTransmission,
    channels,
    notifications,
    unreadCount,
    pendingAckCount,
    highestPriority,
    radioHealth
  };
}
