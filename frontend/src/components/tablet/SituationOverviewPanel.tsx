import {
  AlertTriangle,
  ChevronDown,
  ChevronUp,
  Flame,
  HeartPulse,
  Layers,
  Users,
  Wind
} from 'lucide-react';
import { useState } from 'react';
import type { ScenarioChapter } from '../../director/ScenarioCatalog';
import type { DynamicBuildingFireState } from '../../simulation/DynamicBuildingFireEngine';
import type { QnxOrchestrationState } from '../../simulation/QnxOrchestrationEngine';
import type { DigitalTwinSnapshot } from '../../types/snapshot';
import type {
  MissionLogEntry,
  SystemHealthMetric,
  TabletEmergencyLevel
} from './tabletSyncSelectors';
import type { LiveTabletTelemetry } from './tabletTeamModels';

interface SituationOverviewPanelProps {
  readonly snapshot: DigitalTwinSnapshot;
  readonly scenarioTitle: string;
  readonly originZone: string;
  readonly chapter: ScenarioChapter;
  readonly activeFloorLabel: string;
  readonly qnx: QnxOrchestrationState;
  readonly buildingFire: DynamicBuildingFireState;
  readonly emergencyLevel: TabletEmergencyLevel;
  readonly systemHealth: readonly SystemHealthMetric[];
  readonly missionLog: readonly MissionLogEntry[];
  readonly liveTelemetry: LiveTabletTelemetry;
}

const TIMELINE_STAGES = [
  'Detection',
  'Verification',
  'Dispatch',
  'Evacuation',
  'Suppression',
  'Recovery'
] as const;

const RESPONDER_CHIPS = [
  { id: 'alpha', label: 'Alpha', icon: '🚒', detail: 'Interior fire attack & primary search' },
  { id: 'ems', label: 'EMS', icon: '🚑', detail: 'Triage, medical aid & casualty transport' },
  { id: 'police', label: 'Police', icon: '🚓', detail: 'Perimeter control & access security' },
  { id: 'hazmat', label: 'Hazmat', icon: '🧯', detail: 'Containment, air monitoring & isolation' }
] as const;

export function SituationOverviewPanel({
  snapshot,
  scenarioTitle,
  originZone,
  chapter,
  activeFloorLabel,
  qnx,
  buildingFire,
  emergencyLevel,
  systemHealth,
  missionLog,
  liveTelemetry
}: SituationOverviewPanelProps) {
  const [showDetails, setShowDetails] = useState(false);
  const [expandedChip, setExpandedChip] = useState<string | null>(null);

  const stageIndex = Math.min(
    TIMELINE_STAGES.length - 1,
    Math.floor((Math.max(1, chapter.index) - 1) / 2)
  );

  const peakTempC = Math.round(
    snapshot.heatCells.reduce((max, cell) => Math.max(max, cell.temperatureC), 22)
  );
  const peakCoPpm = Math.round(
    snapshot.gasClouds.reduce((max, gas) => Math.max(max, gas.coPpm), 0)
  );
  const healthySensors = snapshot.sensors.filter((s) => s.health === 'Healthy').length;

  const severityTone =
    emergencyLevel === 'CRITICAL' || emergencyLevel === 'RED'
      ? 'text-red-400'
      : emergencyLevel === 'ORANGE' || emergencyLevel === 'YELLOW'
        ? 'text-amber-400'
        : 'text-emerald-400';

  const evacTotal = Math.max(1, liveTelemetry.personnelInside + liveTelemetry.personnelEvacuated);
  const evacPct = Math.round((liveTelemetry.personnelEvacuated / evacTotal) * 100);
  const totalVictims = Math.max(liveTelemetry.personnelInside, snapshot.occupants.length);

  const confirmDone = chapter.index >= 2;
  const rescueDone = liveTelemetry.personnelInside === 0 && chapter.index >= 6;
  const suppressDone = snapshot.fires.length === 0 && chapter.index >= 7;

  const topObjectives = [
    { id: 'confirm', label: 'Confirm Incident', done: confirmDone },
    { id: 'rescue', label: 'Rescue Victims', done: rescueDone },
    { id: 'suppress', label: 'Suppress Fire', done: suppressDone }
  ] as const;

  const coreItems = [
    {
      label: 'Severity',
      value: emergencyLevel,
      icon: AlertTriangle,
      tone: severityTone
    },
    {
      label: 'Fire Status',
      value: snapshot.fires.length > 0 ? `${snapshot.fires.length} Active` : 'Clear',
      icon: Flame,
      tone: snapshot.fires.length > 0 ? 'text-red-400' : 'text-emerald-400'
    },
    {
      label: 'Smoke Status',
      value: snapshot.smoke.length > 0 ? `${snapshot.smoke.length} Plumes` : 'Clear',
      icon: Wind,
      tone: snapshot.smoke.length > 0 ? 'text-gray-200' : 'text-emerald-400'
    },
    {
      label: 'Victims',
      value: `${liveTelemetry.personnelInside}`,
      icon: Users,
      tone: liveTelemetry.personnelInside > 0 ? 'text-amber-300' : 'text-emerald-300'
    },
    {
      label: 'Medical Required',
      value: `${liveTelemetry.medicalCases}`,
      icon: HeartPulse,
      tone: liveTelemetry.medicalCases > 0 ? 'text-red-300' : 'text-emerald-300'
    },
    {
      label: 'Evacuation',
      value: `${evacPct}%`,
      icon: Layers,
      tone: evacPct >= 80 ? 'text-emerald-400' : 'text-blue-300'
    }
  ] as const;

  return (
    <aside aria-label="Situation Overview" className="flex min-h-0 flex-col gap-3 bg-[#111318] p-4">
      {/* HERO MISSION SUMMARY CARD */}
      <section aria-label="Mission Summary" className="rounded-md bg-[#161922] p-4">
        <div className="flex items-start justify-between gap-3">
          <h2 className="text-lg font-bold leading-snug text-white">🔥 {scenarioTitle}</h2>
          <span
            className={`shrink-0 rounded px-2 py-0.5 font-mono text-xs font-semibold uppercase ${
              emergencyLevel === 'CRITICAL' || emergencyLevel === 'RED'
                ? 'bg-red-950 text-red-300'
                : emergencyLevel === 'ORANGE' || emergencyLevel === 'YELLOW'
                  ? 'bg-amber-950 text-amber-300'
                  : 'bg-emerald-950 text-emerald-300'
            }`}
          >
            {emergencyLevel}
          </span>
        </div>

        <p className="mt-1.5 text-sm text-gray-300">{chapter.leftOverlay.objective}</p>

        <div className="mt-3 flex flex-wrap items-center gap-3 font-mono text-xs text-gray-300 tabular-nums">
          <span>Floor F{activeFloorLabel}</span>
          <span>•</span>
          <span>{totalVictims} Victims</span>
          <span>•</span>
          <span>{liveTelemetry.activeTeams} Teams Deployed</span>
        </div>

        {/* ONLY THREE CORE OBJECTIVES */}
        <div className="mt-3 grid grid-cols-3 gap-2">
          {topObjectives.map((obj) => (
            <div
              key={obj.id}
              className={`rounded px-2.5 py-1.5 text-xs font-medium ${
                obj.done ? 'bg-emerald-950/60 text-emerald-300' : 'bg-[#0e1117] text-gray-200'
              }`}
            >
              <span className="mr-1.5 font-mono">{obj.done ? '✔' : '□'}</span>
              {obj.label}
            </div>
          ))}
        </div>
      </section>

      {/* Horizontal 6-Stage Mission Timeline */}
      <div className="flex items-center justify-between gap-1 overflow-x-auto rounded bg-[#0c0e13] px-2.5 py-2">
        {TIMELINE_STAGES.map((stage, idx) => {
          const active = idx === stageIndex;
          const done = idx < stageIndex;
          return (
            <span
              key={stage}
              className={`shrink-0 rounded px-2 py-0.5 text-xs font-medium ${
                active
                  ? 'bg-blue-600 font-semibold text-white'
                  : done
                    ? 'text-emerald-400'
                    : 'text-gray-500'
              }`}
            >
              {stage}
            </span>
          );
        })}
      </div>

      {/* 6 Core Emergency Metrics */}
      <div className="grid grid-cols-2 gap-2.5 sm:grid-cols-3">
        {coreItems.map((item) => {
          const Icon = item.icon;
          return (
            <div key={item.label} className="rounded bg-[#151820] px-3 py-2.5">
              <div className="flex items-center gap-1.5 text-xs text-gray-400">
                <Icon className="h-3.5 w-3.5 text-gray-400" aria-hidden="true" />
                <span>{item.label}</span>
              </div>
              <div className={`mt-1 font-mono text-base font-semibold tabular-nums ${item.tone}`}>
                {item.value}
              </div>
            </div>
          );
        })}
      </div>

      {/* Responder Chips (Tap to Expand) */}
      <div>
        <div className="flex flex-wrap gap-2">
          {RESPONDER_CHIPS.map((chip) => {
            const isExpanded = expandedChip === chip.id;
            return (
              <button
                key={chip.id}
                type="button"
                aria-expanded={isExpanded}
                onClick={() => setExpandedChip(isExpanded ? null : chip.id)}
                className={`inline-flex items-center gap-1.5 rounded px-2.5 py-1.5 text-xs font-medium transition-colors ${
                  isExpanded
                    ? 'bg-[#1a2436] text-white'
                    : 'bg-[#151820] text-gray-300 hover:bg-[#191d27]'
                }`}
              >
                <span aria-hidden="true">{chip.icon}</span>
                <span>{chip.label}</span>
              </button>
            );
          })}
        </div>
        {expandedChip && (
          <div className="mt-2 rounded bg-[#0c0e13] px-3 py-2 text-xs text-gray-300">
            {RESPONDER_CHIPS.find((c) => c.id === expandedChip)?.detail} •{' '}
            {liveTelemetry.activeTeams} teams active ({liveTelemetry.avgAirRemainingPct}% avg air)
          </div>
        )}
      </div>

      {/* Progressive Disclosure: View Details */}
      <div>
        <button
          type="button"
          onClick={() => setShowDetails((v) => !v)}
          aria-expanded={showDetails}
          className="flex w-full items-center justify-between rounded bg-[#151820] px-3 py-2 text-xs font-medium text-gray-300 hover:bg-[#191d27] hover:text-white"
        >
          <span>{showDetails ? 'Hide Details' : 'View Details'}</span>
          {showDetails ? (
            <ChevronUp className="h-4 w-4" aria-hidden="true" />
          ) : (
            <ChevronDown className="h-4 w-4" aria-hidden="true" />
          )}
        </button>
      </div>

      {showDetails && (
        <div className="flex flex-col gap-2.5 text-xs">
          <dl className="space-y-1.5 rounded bg-[#0c0e13] p-3">
            <div className="flex justify-between gap-2">
              <dt className="text-gray-400">Origin Zone</dt>
              <dd className="text-gray-200">{originZone}</dd>
            </div>
            <div className="flex justify-between gap-2">
              <dt className="text-gray-400">Threat Level</dt>
              <dd className="text-gray-200">{qnx.missionState.threatLevel}</dd>
            </div>
            <div className="flex justify-between gap-2">
              <dt className="text-gray-400">Temp / CO / Vis</dt>
              <dd className="font-mono text-gray-200 tabular-nums">
                {peakTempC}°C • {peakCoPpm} ppm • {buildingFire.visibilityM.toFixed(1)}m
              </dd>
            </div>
            <div className="flex justify-between gap-2">
              <dt className="text-gray-400">Sensors Online</dt>
              <dd className="font-mono text-gray-200 tabular-nums">
                {healthySensors}/{snapshot.sensors.length}
              </dd>
            </div>
          </dl>

          <div className="rounded bg-[#0c0e13] p-3">
            <div className="mb-1.5 text-xs font-semibold uppercase tracking-wider text-gray-400">
              System Health
            </div>
            <div className="grid grid-cols-2 gap-1.5 font-mono text-xs">
              {systemHealth.map((m) => (
                <div key={m.id} className="flex items-center justify-between text-gray-300">
                  <span className="text-gray-400">{m.label}</span>
                  <span
                    className={
                      m.status === 'crit'
                        ? 'text-red-400'
                        : m.status === 'warn'
                          ? 'text-amber-400'
                          : 'text-emerald-400'
                    }
                  >
                    {m.value}
                  </span>
                </div>
              ))}
            </div>
          </div>

          <div aria-label="Mission Log" className="rounded bg-[#0c0e13] p-3">
            <div className="mb-1.5 flex items-center justify-between text-xs font-semibold uppercase tracking-wider text-gray-400">
              <span>Mission Log</span>
              <span>{missionLog.length}</span>
            </div>
            <ul className="max-h-36 space-y-1 overflow-y-auto font-mono text-xs">
              {[...missionLog]
                .reverse()
                .slice(0, 12)
                .map((entry) => (
                  <li key={entry.id} className="flex items-start gap-2">
                    <span className="shrink-0 text-gray-500">{entry.timestampLabel}</span>
                    <span className="text-gray-300">{entry.summary}</span>
                  </li>
                ))}
            </ul>
          </div>
        </div>
      )}
    </aside>
  );
}
