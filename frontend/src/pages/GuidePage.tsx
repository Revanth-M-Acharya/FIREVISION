import { useMemo, useState } from 'react';
import { BookOpen, Search } from 'lucide-react';
import { StatusBadge } from '../components/StatusBadge';
import type { DigitalTwinSnapshot } from '../types/snapshot';

interface GuideSection {
  readonly id: string;
  readonly group: 'Architecture' | 'Subsystems' | 'Operations';
  readonly title: string;
  readonly summary: string;
  readonly details: readonly string[];
}

const GUIDE_SECTIONS: readonly GuideSection[] = [
  {
    id: 'boundary',
    group: 'Architecture',
    title: 'Software-Only Boundary & Pipeline',
    summary:
      'Zero hardware, ESP32, or external 3D models; pure simulation -> QNX -> Digital Twin -> UI flow.',
    details: [
      'Pipeline order: Phase 5 Simulation -> Phase 2 BSM -> Phase 3 Sensor Fusion & AI -> Phase 4 Digital Twin -> Phase 6 Mission Engine -> Phase 7 Frontend.',
      'The React/Three.js frontend ONLY visualizes immutable snapshots; it never calculates fire prediction, A*/Dijkstra routes, risk scores, or automatic dispatches.'
    ]
  },
  {
    id: 'qnx',
    group: 'Subsystems',
    title: 'Phase 1–2: QNX Neutrino & Building State Engine',
    summary:
      'Safety-critical C++17 services running under QNX SDP 8.0 owning the authoritative Building State Model.',
    details: [
      'Single-owner thread model with lock-free atomic std::shared_ptr<const Snapshot> handoff.',
      'StaticBuildingDigitalModel holds floors, rooms, corridors, zones, doors, stairs, elevators, exits, and topological graphs.'
    ]
  },
  {
    id: 'fusion',
    group: 'Subsystems',
    title: 'Phase 3–4: Sensor Fusion, Risk & Digital Twin',
    summary:
      'Multi-sensor confidence fusion, fire spread prediction, hazard scoring, and Digital Twin rendering state.',
    details: [
      'Detects degraded or conflicting sensors and propagates uncertainty into Hazard and Risk snapshots.',
      'Three.js Digital Twin procedurally builds BoxGeometry, ExtrudeGeometry, ShapeGeometry, CapsuleGeometry, TubeGeometry, custom GLSL shaders, paired with static CC0 GLB equipment props.'
    ]
  },
  {
    id: 'mission',
    group: 'Operations',
    title: 'Phase 6: Mission Engine & Advisory-Only Rule',
    summary:
      'Victim prioritization, firefighter pairing (Primary/Backup/RIT), isolated safe routing, and 13-state FSM.',
    details: [
      'SafeRoutePlanner encapsulates A* and Dijkstra over dynamic hazard weights.',
      'CommandRecommendationEngine emits strictly advisory_only = true suggestions requiring human Incident Commander confirmation and rationale.'
    ]
  },
  {
    id: 'replay',
    group: 'Operations',
    title: 'Phase 6.9 / 7.7: Black Box Replay & Integrity Verification',
    summary:
      'Deterministic FVMR journaling with 64-bit FNV-1a checksums and strict read-only replay locks.',
    details: [
      'When Replay Mode is active, planner mutations, replanning triggers, and advisory actions are locked out.',
      'Operators can scrub ticks, manage bookmarks, inspect BSM/Graph version lineage, and export signed JSON audit records.'
    ]
  }
];

export default function GuidePage({ snapshot }: { readonly snapshot: DigitalTwinSnapshot }) {
  const [query, setQuery] = useState('');
  const [selectedId, setSelectedId] = useState('boundary');

  const filtered = useMemo(() => {
    const q = query.trim().toLowerCase();
    if (!q) {
      return GUIDE_SECTIONS;
    }
    return GUIDE_SECTIONS.filter(
      (s) =>
        s.title.toLowerCase().includes(q) ||
        s.summary.toLowerCase().includes(q) ||
        s.details.some((d) => d.toLowerCase().includes(q))
    );
  }, [query]);

  const active = filtered.find((s) => s.id === selectedId) ?? filtered[0];

  return (
    <div className="space-y-4">
      <div className="flex flex-wrap items-center justify-between gap-2">
        <h1 className="flex items-center gap-2 text-base font-semibold text-fv-text">
          <BookOpen className="h-4 w-4 text-fv-primary" aria-hidden="true" />
          Interactive Operator & Architecture Guide
        </h1>
        <StatusBadge tone="warning" label="Sample Walkthrough Uses Simulated Incident Data" />
      </div>

      <div className="grid grid-cols-1 gap-4 lg:grid-cols-12">
        <aside
          aria-label="Guide topics"
          className="space-y-3 rounded border border-fv-border bg-fv-panel p-3 lg:col-span-4"
        >
          <div>
            <label htmlFor="guide-search" className="block text-xs font-medium text-fv-muted">
              Search Documentation
            </label>
            <div className="relative mt-1">
              <Search
                className="pointer-events-none absolute left-2.5 top-2.5 h-3.5 w-3.5 text-fv-muted"
                aria-hidden="true"
              />
              <input
                id="guide-search"
                type="search"
                value={query}
                onChange={(e) => setQuery(e.target.value)}
                placeholder="Filter architecture, replay, BSM..."
                className="w-full rounded border border-fv-border bg-fv-bg py-1.5 pl-8 pr-2 text-xs text-fv-text"
              />
            </div>
          </div>

          <ul className="space-y-1">
            {filtered.map((sec) => {
              const selected = sec.id === active?.id;
              return (
                <li key={sec.id}>
                  <button
                    type="button"
                    onClick={() => setSelectedId(sec.id)}
                    aria-current={selected ? 'true' : undefined}
                    className={`w-full rounded px-2.5 py-2 text-left text-xs ${
                      selected
                        ? 'bg-fv-primary text-white'
                        : 'bg-fv-secondary/50 text-fv-text hover:bg-fv-secondary'
                    }`}
                  >
                    <span className="block text-[10px] uppercase opacity-80">{sec.group}</span>
                    <span className="font-medium">{sec.title}</span>
                  </button>
                </li>
              );
            })}
          </ul>
        </aside>

        <section className="space-y-4 rounded border border-fv-border bg-fv-panel p-5 lg:col-span-8">
          {active ? (
            <>
              <div>
                <span className="text-[11px] font-semibold uppercase tracking-wider text-fv-primary">
                  {active.group}
                </span>
                <h2 className="mt-1 text-lg font-semibold text-fv-text">{active.title}</h2>
                <p className="mt-1 text-sm text-fv-muted">{active.summary}</p>
              </div>
              <ul className="list-disc space-y-2 pl-5 text-xs leading-relaxed text-fv-text">
                {active.details.map((line) => (
                  <li key={line}>{line}</li>
                ))}
              </ul>
            </>
          ) : (
            <p className="text-xs text-fv-muted">No documentation sections match your search.</p>
          )}

          <div className="rounded-lg border border-fv-border bg-fv-secondary/40 p-4 text-xs">
            <h3 className="font-semibold text-fv-text">System Data Flow Architecture</h3>
            <div className="mt-2.5 flex flex-wrap items-center gap-1 text-[10px]">
              {[
                'Phase 5 Sim',
                `Phase 2 BSM v${snapshot.versions.bsmVersion}`,
                'Phase 3 Fusion/AI',
                'Phase 4 Twin',
                `Phase 6 Mission v${snapshot.versions.missionVersion}`,
                'Phase 7 UI'
              ].map((node, idx, arr) => (
                <div key={node} className="flex items-center gap-1">
                  <span className="whitespace-nowrap rounded border border-fv-border bg-fv-bg px-1.5 py-0.5 font-mono text-fv-text">
                    {node}
                  </span>
                  {idx < arr.length - 1 && <span className="text-amber-500">→</span>}
                </div>
              ))}
            </div>
          </div>

          <div className="rounded-lg border border-fv-border bg-fv-secondary/30 p-4 text-xs">
            <h3 className="font-semibold text-fv-text">Operator Keyboard Shortcuts</h3>
            <dl className="mt-2 grid grid-cols-2 gap-1.5 text-[11px] sm:grid-cols-3">
              <dt className="font-mono text-amber-400">Space</dt>
              <dd className="col-span-1 text-fv-muted sm:col-span-2">Play / Pause timeline</dd>
              <dt className="font-mono text-amber-400">[ / ]</dt>
              <dd className="col-span-1 text-fv-muted sm:col-span-2">
                Step backward / forward tick
              </dd>
              <dt className="font-mono text-amber-400">R</dt>
              <dd className="col-span-1 text-fv-muted sm:col-span-2">Reset 3D camera isometric</dd>
              <dt className="font-mono text-amber-400">Alt + Up/Down</dt>
              <dd className="col-span-1 text-fv-muted sm:col-span-2">
                Cycle active floor isolation
              </dd>
            </dl>
          </div>
        </section>
      </div>
    </div>
  );
}
