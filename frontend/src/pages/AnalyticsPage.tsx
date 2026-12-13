import { useMemo } from 'react';
import {
  Area,
  AreaChart,
  Bar,
  BarChart,
  CartesianGrid,
  ResponsiveContainer,
  Tooltip,
  XAxis,
  YAxis
} from 'recharts';
import { BarChart3 } from 'lucide-react';
import type { ReplayAdapter } from '../services/ReplayAdapter';
import type { DigitalTwinSnapshot } from '../types/snapshot';

interface AnalyticsPageProps {
  readonly snapshot: DigitalTwinSnapshot;
  readonly replayAdapter: ReplayAdapter;
}

export default function AnalyticsPage({ snapshot, replayAdapter }: AnalyticsPageProps) {
  const responderData = useMemo(
    () =>
      snapshot.firefighters.map((ff) => ({
        callsign: ff.callsign,
        scbaBar: ff.scbaPressureBar,
        heartRate: ff.heartRateBpm
      })),
    [snapshot.firefighters]
  );

  const hazardTrendData = useMemo(
    () =>
      replayAdapter.allFrames
        .filter((_, idx) => idx % 4 === 0)
        .map((frame) => ({
          tick: `T${frame.tick}`,
          maxTempC: Math.max(...frame.heatCells.map((h) => h.temperatureC), 25),
          avgSurvivability: Math.round(
            (frame.occupants.reduce((s, o) => s + o.survivability, 0) /
              Math.max(1, frame.occupants.length)) *
              100
          )
        })),
    [replayAdapter]
  );

  const performanceData = useMemo(
    () => [
      { stage: 'Mission Plan', actualMs: snapshot.metrics.missionGenerationMs, budgetMs: 10 },
      { stage: 'Dynamic Replan', actualMs: snapshot.metrics.incrementalReplanMs, budgetMs: 5 },
      { stage: 'Recommendations', actualMs: snapshot.metrics.recommendationMs, budgetMs: 3 }
    ],
    [snapshot.metrics]
  );

  const confidenceData = useMemo(
    () =>
      snapshot.recommendations.map((rec) => ({
        title: `REC-${rec.id}`,
        confidencePct: Math.round(rec.confidence * 100)
      })),
    [snapshot.recommendations]
  );

  return (
    <div className="space-y-4">
      <div className="flex items-center justify-between gap-2">
        <div className="flex items-center gap-2">
          <BarChart3 className="h-4 w-4 text-fv-primary" aria-hidden="true" />
          <h1 className="text-base font-semibold text-fv-text">
            Operational Analytics — Responders, Survivability &amp; Decision Confidence
          </h1>
        </div>
        <span className="font-mono text-[11px] tabular-nums text-fv-muted">
          Tick {snapshot.tick} • {snapshot.building.zones.length} Zones
        </span>
      </div>

      <div className="grid grid-cols-1 gap-4 lg:grid-cols-2">
        {/* Hazard & Victim Survivability Trend */}
        <section className="rounded-lg border border-fv-border bg-fv-panel p-4 shadow-fv-elevated">
          <h2 className="text-xs font-semibold uppercase tracking-wider text-fv-text">
            Peak Temperature (°C) & Mean Victim Survivability (%) Over Incident Timeline
          </h2>
          <div className="mt-3 h-56 w-full">
            <ResponsiveContainer width="100%" height="100%">
              <AreaChart data={hazardTrendData}>
                <CartesianGrid stroke="#242933" strokeDasharray="3 3" />
                <XAxis dataKey="tick" stroke="#9CA3AF" fontSize={11} />
                <YAxis stroke="#9CA3AF" fontSize={11} />
                <Tooltip
                  contentStyle={{
                    backgroundColor: '#101216',
                    borderColor: '#242933',
                    fontSize: 12
                  }}
                />
                <Area
                  isAnimationActive={false}
                  type="monotone"
                  dataKey="maxTempC"
                  name="Peak Temp (°C)"
                  stroke="#DC2626"
                  fill="#DC2626"
                  fillOpacity={0.22}
                />
                <Area
                  isAnimationActive={false}
                  type="monotone"
                  dataKey="avgSurvivability"
                  name="Survivability (%)"
                  stroke="#2E8B57"
                  fill="#2E8B57"
                  fillOpacity={0.22}
                />
              </AreaChart>
            </ResponsiveContainer>
          </div>
        </section>

        {/* Responder SCBA & Biometrics */}
        <section className="rounded-lg border border-fv-border bg-fv-panel p-4 shadow-fv-elevated">
          <h2 className="text-xs font-semibold uppercase tracking-wider text-fv-text">
            Responder SCBA Pressure (bar) & Heart Rate (bpm)
          </h2>
          <div className="mt-3 h-56 w-full">
            <ResponsiveContainer width="100%" height="100%">
              <BarChart data={responderData}>
                <CartesianGrid stroke="#242933" strokeDasharray="3 3" />
                <XAxis dataKey="callsign" stroke="#9CA3AF" fontSize={11} />
                <YAxis stroke="#9CA3AF" fontSize={11} />
                <Tooltip
                  contentStyle={{
                    backgroundColor: '#101216',
                    borderColor: '#242933',
                    fontSize: 12
                  }}
                />
                <Bar isAnimationActive={false} dataKey="scbaBar" name="SCBA (bar)" fill="#2563EB" />
                <Bar isAnimationActive={false} dataKey="heartRate" name="HR (bpm)" fill="#D97706" />
              </BarChart>
            </ResponsiveContainer>
          </div>
        </section>

        {/* Phase 6 Mission Engine Latency vs Budget */}
        <section className="rounded-lg border border-fv-border bg-fv-panel p-4 shadow-fv-elevated">
          <h2 className="text-xs font-semibold uppercase tracking-wider text-fv-text">
            Mission Engine Latency (ms) vs Safety Budgets
          </h2>
          <div className="mt-3 h-52 w-full">
            <ResponsiveContainer width="100%" height="100%">
              <BarChart data={performanceData}>
                <CartesianGrid stroke="#242933" strokeDasharray="3 3" />
                <XAxis dataKey="stage" stroke="#9CA3AF" fontSize={11} />
                <YAxis stroke="#9CA3AF" fontSize={11} />
                <Tooltip
                  contentStyle={{
                    backgroundColor: '#101216',
                    borderColor: '#242933',
                    fontSize: 12
                  }}
                />
                <Bar
                  isAnimationActive={false}
                  dataKey="actualMs"
                  name="Observed (ms)"
                  fill="#2E8B57"
                />
                <Bar
                  isAnimationActive={false}
                  dataKey="budgetMs"
                  name="Budget (ms)"
                  fill="#525866"
                />
              </BarChart>
            </ResponsiveContainer>
          </div>
        </section>

        {/* Semantic Accessible Summary Table */}
        <section className="rounded-lg border border-fv-border bg-fv-panel p-4 shadow-fv-elevated">
          <h2 className="text-xs font-semibold uppercase tracking-wider text-fv-text">
            Mission Completion & Occupant Rescue Summary (Accessible Data Table)
          </h2>
          <div
            className="table-wrapper mt-3 rounded border border-fv-border"
            tabIndex={0}
            role="region"
            aria-label="Analytics summary table"
          >
            <table className="w-full border-collapse text-left text-xs">
              <caption className="visually-hidden">Current mission status summary</caption>
              <thead className="bg-fv-secondary text-[11px] text-fv-muted">
                <tr>
                  <th scope="col" className="px-2.5 py-1.5">
                    Mission
                  </th>
                  <th scope="col" className="px-2.5 py-1.5">
                    Kind
                  </th>
                  <th scope="col" className="px-2.5 py-1.5">
                    Status
                  </th>
                  <th scope="col" className="px-2.5 py-1.5">
                    Progress
                  </th>
                </tr>
              </thead>
              <tbody className="divide-y divide-fv-border">
                {snapshot.missions.map((m) => (
                  <tr key={m.id}>
                    <th scope="row" className="px-2.5 py-1.5 font-mono font-normal">
                      #{m.id}
                    </th>
                    <td className="px-2.5 py-1.5">{m.kind}</td>
                    <td className="px-2.5 py-1.5">{m.status}</td>
                    <td className="px-2.5 py-1.5 font-mono tabular-nums">
                      {Math.round(m.progressRatio * 100)}%
                    </td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
        </section>

        {/* Recommendation Confidence Distribution */}
        <section className="rounded-lg border border-fv-border bg-fv-panel p-4 shadow-fv-elevated">
          <h2 className="text-xs font-semibold uppercase tracking-wider text-fv-text">
            AI Decision Recommendation Confidence (%)
          </h2>
          <div className="mt-3 h-48 w-full">
            <ResponsiveContainer width="100%" height="100%">
              <BarChart data={confidenceData}>
                <CartesianGrid stroke="#242933" strokeDasharray="3 3" />
                <XAxis dataKey="title" stroke="#9CA3AF" fontSize={11} />
                <YAxis domain={[0, 100]} stroke="#9CA3AF" fontSize={11} />
                <Tooltip
                  contentStyle={{
                    backgroundColor: '#101216',
                    borderColor: '#242933',
                    fontSize: 12
                  }}
                />
                <Bar
                  isAnimationActive={false}
                  dataKey="confidencePct"
                  name="Confidence (%)"
                  fill="#B91C1C"
                />
              </BarChart>
            </ResponsiveContainer>
          </div>
        </section>

        {/* Zone Hazard Heat Summary Matrix */}
        <section className="rounded-lg border border-fv-border bg-fv-panel p-4 shadow-fv-elevated">
          <h2 className="text-xs font-semibold uppercase tracking-wider text-fv-text">
            Building Zone Hazard &amp; Isolation Posture
          </h2>
          <div className="mt-3 grid grid-cols-1 gap-2 sm:grid-cols-2">
            {snapshot.building.zones.map((z) => {
              const heatPct = Math.round(z.hazardScore * 100);
              const tone =
                heatPct >= 70
                  ? 'border-red-700/60 bg-red-950/40 text-red-200'
                  : heatPct >= 40
                    ? 'border-amber-600/60 bg-amber-950/35 text-amber-200'
                    : 'border-emerald-700/50 bg-emerald-950/30 text-emerald-200';
              return (
                <div key={z.id} className={`rounded border px-3 py-2 text-xs ${tone}`}>
                  <div className="flex items-center justify-between">
                    <span className="font-medium">{z.name}</span>
                    <span className="font-mono tabular-nums">{heatPct}% hazard</span>
                  </div>
                  <div className="mt-1 flex items-center justify-between text-[10px] opacity-80">
                    <span>{z.classification}</span>
                    <span>{z.isolated ? 'Isolated' : 'Open'}</span>
                  </div>
                </div>
              );
            })}
          </div>
        </section>
      </div>
    </div>
  );
}
