import type { ScenarioChapter } from '../../director/ScenarioCatalog';
import type { DynamicBuildingFireState } from '../../simulation/DynamicBuildingFireEngine';
import type { QnxOrchestrationState } from '../../simulation/QnxOrchestrationEngine';
import type { DigitalTwinSnapshot } from '../../types/snapshot';
import type {
  MissionLogEntry,
  SystemHealthMetric,
  TabletEmergencyLevel
} from './tabletSyncSelectors';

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
}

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
  missionLog
}: SituationOverviewPanelProps) {
  const affectedFloors = Array.from(
    new Set([
      ...snapshot.fires.map((f) => `F${f.floorId}`),
      ...snapshot.smoke.filter((s) => s.opacity > 0.35).map((s) => `F${s.floorId}`),
      ...snapshot.gasClouds.filter((g) => g.coPpm > 80).map((g) => `F${g.floorId}`)
    ])
  );

  const peakTempC = Math.round(
    snapshot.heatCells.reduce((max, cell) => Math.max(max, cell.temperatureC), 22)
  );
  const peakCoPpm = Math.round(
    snapshot.gasClouds.reduce((max, gas) => Math.max(max, gas.coPpm), 0)
  );
  const avgSmokeOpacity =
    snapshot.smoke.reduce((acc, s) => acc + s.opacity, 0) / Math.max(1, snapshot.smoke.length);
  const airQualityLabel =
    peakCoPpm > 180 || avgSmokeOpacity > 0.5
      ? `Hazardous (${peakCoPpm} ppm CO)`
      : peakCoPpm > 40 || avgSmokeOpacity > 0.2
        ? `Degraded (${peakCoPpm} ppm CO)`
        : 'Nominal Clean Air';

  const healthySensors = snapshot.sensors.filter((s) => s.health === 'Healthy').length;
  const avgHazard =
    snapshot.building.zones.reduce((acc, z) => acc + z.hazardScore, 0) /
    Math.max(1, snapshot.building.zones.length);
  const buildingHealthPct = Math.max(12, Math.round((1 - avgHazard * 0.65) * 100));

  const hazardsList: string[] = [];
  if (snapshot.fires.length > 0) hazardsList.push(`${snapshot.fires.length} Thermal Fire`);
  if (snapshot.smoke.length > 0) hazardsList.push(`${snapshot.smoke.length} Smoke Plume`);
  if (snapshot.gasClouds.length > 0) hazardsList.push(`${snapshot.gasClouds.length} Gas Pocket`);

  const severityTone =
    emergencyLevel === 'CRITICAL' || emergencyLevel === 'RED'
      ? 'text-red-400'
      : emergencyLevel === 'ORANGE' || emergencyLevel === 'YELLOW'
        ? 'text-amber-400'
        : 'text-emerald-400';

  const rows: readonly { label: string; value: string; accentClass?: string }[] = [
    { label: 'Scenario', value: scenarioTitle },
    {
      label: 'Severity',
      value: `${emergencyLevel} (${qnx.missionState.threatLevel})`,
      accentClass: severityTone
    },
    { label: 'Zone', value: originZone, accentClass: 'text-amber-300' },
    {
      label: 'Hazards',
      value: hazardsList.length > 0 ? hazardsList.join(' • ') : 'None Detected',
      accentClass: hazardsList.length > 0 ? 'text-red-300' : 'text-emerald-300'
    },
    {
      label: 'Affected Floor',
      value: affectedFloors.length > 0 ? affectedFloors.join(', ') : `F${activeFloorLabel}`
    },
    {
      label: 'Temp / Air',
      value: `${peakTempC}°C • ${airQualityLabel}`,
      accentClass:
        peakTempC > 120 ? 'text-red-400' : peakTempC > 55 ? 'text-amber-400' : 'text-gray-100'
    },
    { label: 'Visibility', value: `${buildingFire.visibilityM.toFixed(1)} m` },
    {
      label: 'Sensors / Bldg',
      value: `${healthySensors}/${snapshot.sensors.length} • ${buildingHealthPct}%`,
      accentClass:
        healthySensors < snapshot.sensors.length || buildingHealthPct < 65
          ? 'text-amber-400'
          : 'text-emerald-400'
    },
    { label: 'Phase', value: chapter.leftOverlay.objective },
    { label: 'Chapter', value: `Ch ${String(chapter.index).padStart(2, '0')} — ${chapter.title}` },
    {
      label: 'System State',
      value: `${qnx.missionState.schedulerState} • ${qnx.missionState.currentMode}`
    }
  ];

  return (
    <aside
      aria-label="Situation Overview"
      className="flex min-h-0 flex-col border-t border-[#2b313d] bg-[#111318] lg:border-l lg:border-t-0"
    >
      {/* Situation Overview Header */}
      <div className="border-b border-[#2b313d] bg-[#0d0f14] px-2.5 py-1.5">
        <div className="text-[10px] font-semibold uppercase tracking-wider text-gray-300">
          Situation Overview
        </div>
      </div>

      {/* Key-Value Telemetry List */}
      <dl className="divide-y divide-[#1d222c] px-2.5 py-0.5 text-[10px]">
        {rows.map((row) => (
          <div key={row.label} className="flex items-start justify-between gap-2 py-1">
            <dt className="shrink-0 text-[9px] uppercase tracking-wide text-gray-400">
              {row.label}
            </dt>
            <dd
              className={`text-right font-mono text-[9.5px] font-semibold ${row.accentClass ?? 'text-gray-100'}`}
            >
              {row.value}
            </dd>
          </div>
        ))}
      </dl>

      {/* Live System Health */}
      <div className="border-y border-[#2b313d] bg-[#0d0f14] px-2.5 py-1.5">
        <div className="mb-1 text-[9px] font-semibold uppercase tracking-wider text-gray-300">
          System Health
        </div>
        <div className="grid grid-cols-2 gap-1 font-mono text-[9px]">
          {systemHealth.map((m) => (
            <div
              key={m.id}
              className="flex items-center justify-between rounded-sm border border-[#222834] bg-[#11141b] px-1.5 py-0.5"
            >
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

      {/* Live Auto-Generated Read-Only Mission Log */}
      <div
        aria-label="Mission Log"
        className="flex min-h-[120px] flex-1 flex-col overflow-hidden bg-[#0c0e12]"
      >
        <div className="flex items-center justify-between border-b border-[#222834] bg-[#0e1015] px-2.5 py-1">
          <span className="text-[9px] font-semibold uppercase tracking-wider text-gray-300">
            Mission Log (Read-Only)
          </span>
          <span className="font-mono text-[9px] text-gray-400">{missionLog.length} entries</span>
        </div>
        <ul className="flex-1 divide-y divide-[#1a1f28] overflow-y-auto px-2.5 py-1 font-mono text-[9.5px]">
          {[...missionLog].reverse().map((entry) => (
            <li key={entry.id} className="flex items-start gap-2 py-1">
              <span className="shrink-0 text-amber-400">{entry.timestampLabel}</span>
              <span
                className={
                  entry.severity === 'critical'
                    ? 'text-red-300'
                    : entry.severity === 'warning'
                      ? 'text-amber-200'
                      : entry.severity === 'success'
                        ? 'text-emerald-300'
                        : 'text-gray-300'
                }
              >
                {entry.summary}
              </span>
            </li>
          ))}
        </ul>
      </div>
    </aside>
  );
}
