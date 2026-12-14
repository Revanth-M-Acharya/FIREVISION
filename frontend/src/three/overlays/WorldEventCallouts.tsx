import { memo, useMemo } from 'react';
import { Html } from '@react-three/drei';
import { useScenarioDirectorStore } from '../../state/useScenarioDirectorStore';
import type { DigitalTwinSnapshot } from '../../types/snapshot';

interface WorldEventCalloutsProps {
  readonly snapshot: DigitalTwinSnapshot;
}

interface FloatingCalloutSpec {
  readonly id: string;
  readonly headline: string;
  readonly description: string;
  readonly qnxAction: string;
  readonly result: string;
  readonly position: readonly [number, number, number];
  readonly kind: 'event' | 'building';
  readonly critical?: boolean;
  readonly active: boolean;
}

export const WorldEventCallouts = memo(function WorldEventCallouts({
  snapshot
}: WorldEventCalloutsProps) {
  const worldCalloutsVisible = useScenarioDirectorStore((s) => s.worldCalloutsVisible);
  const tick = snapshot.tick;

  const callouts = useMemo<readonly FloatingCalloutSpec[]>(() => {
    const trapped = snapshot.occupants.find((o) => o.trapped);
    const ffLead = snapshot.firefighters[0];

    const events: FloatingCalloutSpec[] = [
      {
        id: 'ev-smoke',
        headline: 'THERMAL LAB 201 — SMOKE DETECTED',
        description: 'QNX detected optical smoke density rise (+38%/min).',
        qnxAction: 'Decision: Elevate polling & arm fusion voting',
        result: 'Result: Early warning gained 14s lead time.',
        position: [18, 12.2, 18],
        kind: 'event',
        active: tick >= 4 && tick <= 6
      },
      {
        id: 'ev-thermal',
        headline: 'THERMAL LAB 201 — LITHIUM RUNAWAY',
        description: 'QNX confirmed thermal runaway across IR-CAM-201 & BMS-203.',
        qnxAction: 'Decision: Seal Fire Door FD-12 & Isolate HVAC',
        result: 'Result: Smoke contained inside isolation zone.',
        position: [18, 13.8, 18],
        kind: 'event',
        critical: true,
        active: tick >= 7 && tick <= 13
      },
      {
        id: 'ev-evac',
        headline: 'EVACUATION GRAPH RECOMPUTED',
        description: 'Corridor B contaminated; QNX rerouted civilians to Stair-A.',
        qnxAction: 'Decision: Reserve Stair-B for rescue crews',
        result: 'Result: 10/10 workers reach Muster Zone A.',
        position: [104, 12.5, 68],
        kind: 'event',
        active: tick >= 14 && tick <= 21
      },
      {
        id: 'ev-dispatch',
        headline: 'MULTI-AGENCY DISPATCH SYNCHRONIZED',
        description: 'QNX transmitted fire class & victim coordinates to responders.',
        qnxAction: 'Decision: Clear SW gate & stage ALS trauma bay',
        result: 'Result: Zero blind entry; dedicated ingress ready.',
        position: [64, 6.5, 92],
        kind: 'event',
        active: tick >= 22 && tick <= 25
      },
      {
        id: 'ev-robot',
        headline: 'RECON-BOT-01 OVERWATCH ACTIVE',
        description: 'QNX isolated degraded GAS-201 inside its microkernel.',
        qnxAction: 'Decision: Bypass North Portal via Stair-B (-38s)',
        result: 'Result: Zero service cascade; safe entry locked.',
        position: [34, 11.4, 28],
        kind: 'event',
        active: tick >= 26 && tick <= 28
      },
      {
        id: 'ev-supp',
        headline: 'SUPPRESSION & VICTIM EXTRACTION',
        description: 'QNX coordinates deluge sprinklers, E1-LEAD, and E1-RESCUE.',
        qnxAction: 'Decision: Maintain +35 Pa Stair-B airlock',
        result: 'Result: HRR decaying 90%; Server 202 protected.',
        position: [
          ffLead ? ffLead.position.x : 30,
          (ffLead ? ffLead.position.y : 6.8) + 5.6,
          ffLead ? ffLead.position.z : 24
        ],
        kind: 'event',
        critical: true,
        active: tick >= 29 && tick <= 31
      },
      {
        id: 'ev-rescued',
        headline: 'VICTIM RESCUED — HANDOFF TO EMS',
        description: 'QNX guided E1-RESCUE to extract Occupant-01 safely.',
        qnxAction: 'Decision: Initiate ALS oxygen & hospital transfer',
        result: 'Result: Survivability restored 25% → 92%.',
        position: [
          trapped ? trapped.position.x : 76,
          (trapped ? trapped.position.y : 4.0) + 5.2,
          trapped ? trapped.position.z : 56
        ],
        kind: 'event',
        active: tick >= 32 && tick <= 35
      },
      {
        id: 'ev-done',
        headline: 'MISSION COMPLETE — QNX VERIFIED SAFE',
        description: 'Zero hotspots; smoke purged; 480V bus & Black Box sealed.',
        qnxAction: 'Decision: Archive FNV-1a signed mission log',
        result: 'Result: 100% RT deadlines met; zero fatalities.',
        position: [70, 22, 42],
        kind: 'event',
        active: tick >= 36
      }
    ];

    const buildingLabels: FloatingCalloutSpec[] = [
      {
        id: 'bld-lab',
        headline: 'Thermal Lab 201',
        description: '',
        qnxAction: '',
        result: '',
        position: [18, 9.4, 10],
        kind: 'building',
        active: true
      },
      {
        id: 'bld-srv',
        headline: 'Server Room 202',
        description: '',
        qnxAction: '',
        result: '',
        position: [50, 9.4, 10],
        kind: 'building',
        active: true
      },
      {
        id: 'bld-exit',
        headline: 'Stair-A Exit',
        description: '',
        qnxAction: '',
        result: '',
        position: [108, 9.4, 74],
        kind: 'building',
        active: true
      }
    ];

    return [...events.filter((e) => e.active), ...buildingLabels];
  }, [snapshot.occupants, snapshot.firefighters, tick]);

  if (!worldCalloutsVisible) {
    return null;
  }

  return (
    <group name="world-event-callouts">
      {callouts.map((c) => (
        <Html
          key={c.id}
          position={[c.position[0], c.position[1], c.position[2]]}
          center
          distanceFactor={58}
          zIndexRange={[10, 0]}
        >
          {c.kind === 'event' ? (
            <div className="pointer-events-none flex flex-col items-center transition-all duration-300">
              <div
                className={`w-[216px] rounded-md border bg-[#07090d]/88 px-2.5 py-1.5 text-left shadow-xl backdrop-blur-md ${
                  c.critical
                    ? 'border-red-500/85 shadow-[0_0_24px_rgba(220,38,38,0.35)]'
                    : 'border-amber-400/80 shadow-[0_0_18px_rgba(217,119,6,0.22)]'
                }`}
              >
                <div className="flex items-center gap-1.5 font-mono text-[9.5px] font-bold uppercase tracking-wider text-amber-300">
                  {c.critical && (
                    <span
                      className="h-1.5 w-1.5 shrink-0 animate-pulse rounded-full bg-red-500"
                      aria-hidden="true"
                    />
                  )}
                  <span className="truncate">{c.headline}</span>
                </div>
                <div className="mt-1 space-y-0.5 text-[10px] leading-tight">
                  <div className="text-fv-text">{c.description}</div>
                  <div className="font-mono text-[9px] text-amber-400/80">↓</div>
                  <div className="font-mono text-[9.5px] text-sky-300">
                    {c.qnxAction.replace(/^Decision:\s*/i, '')}
                  </div>
                  <div className="font-mono text-[9px] text-emerald-400/80">↓</div>
                  <div className="font-mono text-[9.5px] font-medium text-emerald-300">
                    {c.result.replace(/^Result:\s*/i, '')}
                  </div>
                </div>
              </div>
              <div className="h-2.5 w-0.5 bg-amber-400/90" />
              <div className="h-1.5 w-1.5 rotate-45 border-b border-r border-amber-400 bg-amber-400" />
            </div>
          ) : (
            <div className="fv-glass pointer-events-none inline-flex items-center gap-1.5 whitespace-nowrap px-2 py-0.5 font-mono text-[9px] text-fv-text">
              <span className="h-1.5 w-1.5 rounded-full bg-amber-400" aria-hidden="true" />
              {c.headline}
            </div>
          )}
        </Html>
      ))}
    </group>
  );
});
