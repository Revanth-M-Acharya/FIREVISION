import type { DigitalTwinSnapshot } from '../../types/snapshot';
import { formatDurationSeconds } from '../../utils/formatters';
import type { ScenarioDefinition } from '../ScenarioCatalog';
import { buildScenarioRadioScript } from './ScenarioRadioScript';
import type {
  RadioHealthStatus,
  RadioNotificationItem,
  RadioPriority,
  RadioTransmission,
  TransmissionStatus
} from './radioTypes';

export interface MappedRadioStream {
  readonly delivered: readonly RadioTransmission[];
  readonly queue: readonly RadioTransmission[];
}

/**
 * Deterministically maps ScenarioRadioScript beats against cumulative StoryClock
 * mission elapsed time into Delivered (History) and Pending (TransmissionQueue) streams.
 */
export function mapRadioTransmissions(
  scenario: ScenarioDefinition,
  missionElapsedS: number,
  snapshot: DigitalTwinSnapshot,
  acknowledgedIds: ReadonlySet<string>,
  readIds: ReadonlySet<string>
): MappedRadioStream {
  const beats = buildScenarioRadioScript(scenario);
  const delivered: RadioTransmission[] = [];
  const queue: RadioTransmission[] = [];

  // Compute cumulative chapter start seconds
  const chapterStartS: number[] = [];
  let acc = 0;
  for (const ch of scenario.chapters) {
    chapterStartS.push(acc);
    acc += Math.max(1, ch.estimatedDurationS);
  }

  for (const beat of beats) {
    const chIdx = Math.max(0, Math.min(scenario.chapters.length - 1, beat.chapterNumber - 1));
    const ch = scenario.chapters[chIdx]!;
    const chDuration = Math.max(1, ch.estimatedDurationS);
    const beatElapsedS = Math.round((chapterStartS[chIdx] ?? 0) + chDuration * beat.offsetFraction);
    const beatTick = Number(
      (ch.tickStart + (ch.tickEnd - ch.tickStart) * beat.offsetFraction).toFixed(1)
    );
    const id = `${scenario.id}-${beat.idSuffix}`;
    const ageFromNowS = missionElapsedS - beatElapsedS;

    let status: TransmissionStatus = 'Pending';
    if (ageFromNowS >= 0) {
      if (acknowledgedIds.has(id)) {
        status = 'Acknowledged';
      } else if (beat.requiresAcknowledgement && ageFromNowS > 45) {
        status = 'Expired';
      } else if (readIds.has(id)) {
        status = 'Read';
      } else {
        status = 'Delivered';
      }
    }

    const tx: RadioTransmission = {
      id,
      timestampMs: snapshot.timestampMs - Math.max(0, ageFromNowS) * 1000,
      missionTimeLabel: formatDurationSeconds(beatElapsedS),
      missionTimeS: beatElapsedS,
      storyTick: beatTick,
      scenarioId: scenario.id,
      scenarioTitle: scenario.title,
      chapterIndex: chIdx,
      chapterTitle: ch.title,
      speaker: beat.speaker,
      role: beat.role,
      channel: beat.channel,
      priority: beat.priority,
      kind: beat.kind,
      transcript: beat.transcript,
      audioPlaceholder: `CH-${beat.channel.replace(/\s+/g, '')} • ${formatDurationSeconds(beatElapsedS)} [${chDuration}s slot]`,
      location: scenario.originZone,
      targetTeam: beat.targetTeam,
      requiresAcknowledgement: beat.requiresAcknowledgement,
      status
    };

    if (ageFromNowS >= 0) {
      delivered.push(tx);
    } else {
      queue.push(tx);
    }
  }

  delivered.sort((a, b) => a.missionTimeS - b.missionTimeS);
  queue.sort((a, b) => a.missionTimeS - b.missionTimeS);

  return { delivered, queue };
}

export function buildRadioNotifications(
  delivered: readonly RadioTransmission[]
): readonly RadioNotificationItem[] {
  const unread = delivered.filter(
    (t) => t.status === 'Delivered' || (t.requiresAcknowledgement && t.status !== 'Acknowledged')
  );
  return unread
    .slice(-3)
    .reverse()
    .map((tx) => {
      const label: RadioNotificationItem['label'] =
        tx.priority === 'CRITICAL' || tx.priority === 'EMERGENCY'
          ? 'HIGH PRIORITY'
          : tx.channel === 'COMMAND' || tx.kind === 'Mission Update'
            ? 'COMMAND UPDATE'
            : 'NEW RADIO MESSAGE';
      return {
        id: `notif-${tx.id}`,
        transmissionId: tx.id,
        label,
        channel: tx.channel,
        priority: tx.priority,
        summary: `${tx.speaker}: ${tx.transcript}`,
        missionTimeLabel: tx.missionTimeLabel
      };
    });
}

export function resolveHighestPriority(delivered: readonly RadioTransmission[]): RadioPriority {
  if (delivered.some((t) => t.priority === 'EMERGENCY')) return 'EMERGENCY';
  if (delivered.some((t) => t.priority === 'CRITICAL')) return 'CRITICAL';
  if (delivered.some((t) => t.priority === 'WARNING')) return 'WARNING';
  if (delivered.some((t) => t.priority === 'MISSION_COMPLETE')) return 'MISSION_COMPLETE';
  return 'INFO';
}

export function deriveRadioHealthStatus(snapshot: DigitalTwinSnapshot): RadioHealthStatus {
  const nominal = snapshot.feedStatus === 'Nominal';
  const degraded = snapshot.feedStatus === 'Degraded' || snapshot.feedStatus === 'Stale';
  return {
    signalStrengthDbm: nominal ? -58 : degraded ? -74 : -92,
    encryptedLink: 'AES-256 QNX-MESH',
    qnxMessaging: nominal ? 'IPC Pulse Nominal' : 'Fallback Buffer',
    missionBus: `${snapshot.sourceMode} (v${snapshot.versions.snapshotVersion})`,
    networkLatencyMs: snapshot.feedAgeMs,
    packetIntegrityPct: nominal ? 100 : degraded ? 96 : 0,
    radioHealth: nominal ? 'Nominal' : degraded ? 'Degraded' : 'Disconnected',
    connectionStatus: snapshot.feedStatus === 'Disconnected' ? 'Offline' : 'Mesh Locked'
  };
}
