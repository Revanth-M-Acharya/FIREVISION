import type { ScenarioChapter } from '../../director/ScenarioCatalog';
import type { QnxOrchestrationState } from '../../simulation/QnxOrchestrationEngine';
import type { DynamicBuildingFireState } from '../../simulation/DynamicBuildingFireEngine';
import type { DigitalTwinSnapshot } from '../../types/snapshot';

interface SituationOverviewPanelProps {
  readonly snapshot: DigitalTwinSnapshot;
  readonly scenarioTitle: string;
  readonly originZone: string;
  readonly chapter: ScenarioChapter;
  readonly activeFloorLabel: string;
  readonly qnx: QnxOrchestrationState;
  readonly buildingFire: DynamicBuildingFireState;
}

export function SituationOverviewPanel({
  snapshot,
  scenarioTitle,
  originZone,
  chapter,
  activeFloorLabel,
  qnx,
  buildingFire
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
    qnx.missionState.threatLevel === 'Critical'
      ? 'text-red-400'
      : qnx.missionState.threatLevel === 'Elevated' || qnx.missionState.threatLevel === 'High'
        ? 'text-amber-400'
        : 'text-emerald-400';

  const rows: readonly { label: string; value: string; accentClass?: string }[] = [
    { label: 'Current Scenario', value: scenarioTitle },
    { label: 'Incident Severity', value: qnx.missionState.threatLevel, accentClass: severityTone },
    { label: 'Current Zone', value: originZone, accentClass: 'text-amber-300' },
    {
      label: 'Detected Hazards',
      value: hazardsList.length > 0 ? hazardsList.join(' • ') : 'None Detected',
      accentClass: hazardsList.length > 0 ? 'text-red-300' : 'text-emerald-300'
    },
    {
      label: 'Affected Floor',
      value: affectedFloors.length > 0 ? affectedFloors.join(', ') : `F${activeFloorLabel}`
    },
    {
      label: 'Temperature',
      value: `${peakTempC} °C Peak`,
      accentClass:
        peakTempC > 120 ? 'text-red-400' : peakTempC > 55 ? 'text-amber-400' : 'text-gray-100'
    },
    { label: 'Air Quality', value: airQualityLabel },
    { label: 'Visibility', value: `${buildingFire.visibilityM.toFixed(1)} m` },
    {
      label: 'Sensor Health',
      value: `${healthySensors}/${snapshot.sensors.length} Online`,
      accentClass: healthySensors < snapshot.sensors.length ? 'text-amber-400' : 'text-emerald-400'
    },
    {
      label: 'Building Health',
      value: `${buildingHealthPct}% Structural`,
      accentClass: buildingHealthPct < 65 ? 'text-amber-400' : 'text-emerald-400'
    },
    { label: 'Mission Phase', value: chapter.leftOverlay.objective },
    {
      label: 'Current Chapter',
      value: `Ch ${String(chapter.index).padStart(2, '0')} — ${chapter.title}`
    },
    {
      label: 'System State',
      value: `${qnx.missionState.schedulerState} • ${qnx.missionState.currentMode}`
    }
  ];

  return (
    <aside
      aria-label="Situation Overview"
      className="flex flex-col border-t border-[#2b313d] bg-[#111318] lg:border-l lg:border-t-0"
    >
      <div className="border-b border-[#2b313d] bg-[#0d0f14] px-3 py-2">
        <div className="text-[10px] font-semibold uppercase tracking-wider text-gray-300">
          Situation Overview
        </div>
        <div className="mt-0.5 font-mono text-[10px] text-gray-400">
          Live Read-Only QNX Telemetry
        </div>
      </div>

      <dl className="flex-1 divide-y divide-[#1f242e] overflow-y-auto px-3 py-1 text-[11px]">
        {rows.map((row) => (
          <div key={row.label} className="flex items-start justify-between gap-2 py-1.5">
            <dt className="shrink-0 text-[10px] uppercase tracking-wide text-gray-400">
              {row.label}
            </dt>
            <dd
              className={`text-right font-mono text-[10px] font-semibold ${row.accentClass ?? 'text-gray-100'}`}
            >
              {row.value}
            </dd>
          </div>
        ))}
      </dl>
    </aside>
  );
}
