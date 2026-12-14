import type { ScenarioChapter, ScenarioDefinition } from '../../director/ScenarioCatalog';
import type { QnxOrchestrationState } from '../../simulation/QnxOrchestrationEngine';
import type { DigitalTwinSnapshot } from '../../types/snapshot';
import { formatDurationSeconds } from '../../utils/formatters';

export type TabletMissionStatus =
  | 'STANDBY'
  | 'ACTIVE'
  | 'MONITORING'
  | 'HAZARD DETECTED'
  | 'CONTAINMENT'
  | 'EVACUATION'
  | 'SUPPRESSION'
  | 'SEARCH'
  | 'RESCUE'
  | 'RECOVERY'
  | 'MISSION COMPLETE';

export type TabletEmergencyLevel = 'GREEN' | 'YELLOW' | 'ORANGE' | 'RED' | 'CRITICAL';

export interface MissionLogEntry {
  readonly id: string;
  readonly timestampLabel: string;
  readonly elapsedS: number;
  readonly summary: string;
  readonly severity: 'info' | 'warning' | 'critical' | 'success';
}

export interface SystemHealthMetric {
  readonly id: string;
  readonly label: string;
  readonly value: string;
  readonly status: 'ok' | 'warn' | 'crit';
}

export function deriveMissionStatus(
  playing: boolean,
  chapterIndex: number,
  chapterProgress: number,
  snapshot: DigitalTwinSnapshot
): TabletMissionStatus {
  if (!playing && chapterIndex === 0 && chapterProgress === 0 && snapshot.tick === 0) {
    return 'STANDBY';
  }
  if (chapterIndex === 9 && chapterProgress >= 0.99) {
    return 'MISSION COMPLETE';
  }
  switch (chapterIndex + 1) {
    case 1:
      return 'MONITORING';
    case 2:
    case 3:
      return 'HAZARD DETECTED';
    case 4:
      return 'CONTAINMENT';
    case 5:
      return 'EVACUATION';
    case 6:
      return 'ACTIVE';
    case 7:
      return 'SEARCH';
    case 8:
      return 'SUPPRESSION';
    case 9:
      return 'RESCUE';
    case 10:
      return 'RECOVERY';
    default:
      return playing ? 'ACTIVE' : 'MONITORING';
  }
}

export function deriveEmergencyLevel(
  scenarioId: string,
  chapterIndex: number,
  chapterProgress: number,
  snapshot: DigitalTwinSnapshot
): TabletEmergencyLevel {
  const chNum = chapterIndex + 1;
  if (chNum === 1 && snapshot.tick < 2) return 'GREEN';
  if (chNum === 10 && chapterProgress >= 0.65) return 'GREEN';
  if (chNum === 2) return 'YELLOW';
  if (chNum === 3) return 'ORANGE';
  if (
    (scenarioId === 'explosion' && chNum >= 4 && chNum <= 8) ||
    snapshot.fires.some((f) => f.heatReleaseKw >= 1650)
  ) {
    return 'CRITICAL';
  }
  if (chNum >= 4 && chNum <= 7) return 'RED';
  if (chNum === 8) return 'ORANGE';
  if (chNum === 9 || chNum === 10) return 'YELLOW';
  return 'GREEN';
}

/**
 * Generates deterministic, strictly chronological Mission Log entries synced
 * to StoryClock elapsed seconds and current chapter progression.
 * Never holds independent state or timers; resets cleanly when elapsedS === 0.
 */
export function deriveMissionLogEntries(
  scenario: ScenarioDefinition,
  chapterIndex: number,
  elapsedS: number,
  snapshot: DigitalTwinSnapshot
): readonly MissionLogEntry[] {
  const entries: MissionLogEntry[] = [
    {
      id: `${scenario.id}-log-init`,
      timestampLabel: '00:00',
      elapsedS: 0,
      summary: `Mission Initialized — ${scenario.title} (${scenario.originZone})`,
      severity: 'info'
    }
  ];

  // Accumulate StoryClock chapter milestones deterministically
  let cursorS = 0;
  for (let i = 0; i <= Math.min(chapterIndex, scenario.chapters.length - 1); i++) {
    const ch: ScenarioChapter = scenario.chapters[i]!;
    if (i > 0 && cursorS <= elapsedS) {
      entries.push({
        id: `${scenario.id}-ch-${ch.index}`,
        timestampLabel: formatDurationSeconds(Math.round(cursorS)),
        elapsedS: Math.round(cursorS),
        summary: `${ch.title}: ${ch.rightOverlay.aiDecision}`,
        severity:
          ch.index >= 4 && ch.index <= 8
            ? 'critical'
            : ch.index >= 2 && ch.index <= 3
              ? 'warning'
              : 'success'
      });
    }
    // Mid-chapter QNX action milestone derived from StoryClock (50% through chapter)
    const midS = Math.round(cursorS + ch.estimatedDurationS * 0.5);
    if (midS > 0 && midS <= elapsedS) {
      entries.push({
        id: `${scenario.id}-mid-${ch.index}`,
        timestampLabel: formatDurationSeconds(midS),
        elapsedS: midS,
        summary: ch.rightOverlay.safetyImpact,
        severity: ch.index >= 4 && ch.index <= 7 ? 'warning' : 'info'
      });
    }
    cursorS += Math.max(1, ch.estimatedDurationS);
  }

  // Merge verified simulation timeline events up to current snapshot tick (tick > 0 keeps t=0 clean)
  for (const ev of snapshot.timeline) {
    if (ev.tick > 0 && ev.tick <= snapshot.tick) {
      const evElapsed = Math.min(elapsedS, Math.round(ev.tick * 1.5));
      entries.push({
        id: `snap-ev-${ev.sequence}`,
        timestampLabel: formatDurationSeconds(evElapsed),
        elapsedS: evElapsed,
        summary: `${ev.source}: ${ev.summary}`,
        severity:
          ev.severity === 'Critical' ? 'critical' : ev.severity === 'Warning' ? 'warning' : 'info'
      });
    }
  }

  // Deduplicate by summary and return newest last or chronological order
  const seen = new Set<string>();
  const unique = entries.filter((entry) => {
    const key = `${entry.timestampLabel}-${entry.summary}`;
    if (seen.has(key)) return false;
    seen.add(key);
    return true;
  });

  return unique.sort((a, b) => a.elapsedS - b.elapsedS);
}

export function deriveSystemHealthMetrics(
  snapshot: DigitalTwinSnapshot,
  playing: boolean,
  speed: number,
  fps: number,
  qnx: QnxOrchestrationState
): readonly SystemHealthMetric[] {
  return [
    {
      id: 'sim-conn',
      label: 'Sim Link',
      value:
        snapshot.feedStatus === 'Nominal'
          ? `Connected (${snapshot.sourceMode})`
          : snapshot.feedStatus,
      status:
        snapshot.feedStatus === 'Nominal'
          ? 'ok'
          : snapshot.feedStatus === 'Degraded'
            ? 'warn'
            : 'crit'
    },
    {
      id: 'story-clock',
      label: 'StoryClock',
      value: playing ? `Running (${speed}x)` : 'Paused / Hold',
      status: playing ? 'ok' : 'warn'
    },
    {
      id: 'snapshot-ver',
      label: 'Snapshot',
      value: `v${snapshot.versions.snapshotVersion} • ${snapshot.feedAgeMs}ms`,
      status: snapshot.feedAgeMs < 1500 ? 'ok' : 'warn'
    },
    {
      id: 'qnx-rtos',
      label: 'QNX State',
      value: qnx.missionState.schedulerState,
      status: 'ok'
    },
    {
      id: 'sync-lock',
      label: 'Sync State',
      value: `Deterministic (${qnx.missionState.determinismStatus})`,
      status: 'ok'
    },
    {
      id: 'render-fps',
      label: 'Render Rate',
      value: `${fps} FPS • ${snapshot.metrics.missionGenerationMs.toFixed(1)}ms`,
      status: fps >= 45 ? 'ok' : fps >= 25 ? 'warn' : 'crit'
    }
  ];
}
