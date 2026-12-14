import { memo, useMemo } from 'react';
import { Html } from '@react-three/drei';
import { useScenarioDirectorStore } from '../../state/useScenarioDirectorStore';
import type { DigitalTwinSnapshot } from '../../types/snapshot';

interface WorldEventCalloutsProps {
  readonly snapshot: DigitalTwinSnapshot;
}

interface FloatingCalloutSpec {
  readonly id: string;
  readonly label: string;
  readonly sub: string;
  readonly position: readonly [number, number, number];
  readonly kind: 'event' | 'building';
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
        label: 'Smoke Detected',
        sub: 'SMK-201 Optical Density Spike',
        position: [18, 12.2, 18],
        kind: 'event',
        active: tick >= 4 && tick <= 6
      },
      {
        id: 'ev-thermal',
        label: 'Thermal Camera Triggered',
        sub: 'IR-CAM-201 • Li-Ion Runaway',
        position: [18, 13.8, 18],
        kind: 'event',
        active: tick >= 7 && tick <= 10
      },
      {
        id: 'ev-hvac',
        label: 'HVAC Shutdown',
        sub: 'Zone-1 Air Handling Locked',
        position: [52, 13.8, 22],
        kind: 'event',
        active: tick >= 9 && tick <= 15
      },
      {
        id: 'ev-door',
        label: 'Fire Door Closed (FD-12)',
        sub: 'Corridor Smoke Barrier Sealed',
        position: [35, 11.8, 34],
        kind: 'event',
        active: tick >= 12 && tick <= 18
      },
      {
        id: 'ev-victim',
        label: 'Victim Found',
        sub: 'Occupant-01 • P1 Extraction',
        position: [
          trapped ? trapped.position.x : 16,
          (trapped ? trapped.position.y : 6.8) + 4.8,
          trapped ? trapped.position.z : 18
        ],
        kind: 'event',
        active: tick >= 14 && tick <= 31
      },
      {
        id: 'ev-robot',
        label: 'Robot Dispatched',
        sub: 'RECON-BOT-01 Thermal Sweep',
        position: [34, 11.4, 28],
        kind: 'event',
        active: tick >= 16 && tick <= 28
      },
      {
        id: 'ev-ff',
        label: 'Firefighter Entered',
        sub: 'E1-LEAD • Stair-B +35 Pa',
        position: [
          ffLead ? ffLead.position.x : 44,
          (ffLead ? ffLead.position.y : 6.8) + 5.2,
          ffLead ? ffLead.position.z : 30
        ],
        kind: 'event',
        active: tick >= 18 && tick <= 26
      },
      {
        id: 'ev-supp',
        label: 'Suppression Started',
        sub: 'Deluge + Twin Hoselines Active',
        position: [20, 13.5, 22],
        kind: 'event',
        active: tick >= 24 && tick <= 32
      },
      {
        id: 'ev-rescued',
        label: 'Victim Evacuated',
        sub: 'Handed Off to EMS-MEDIC-01',
        position: [108, 9.5, 82],
        kind: 'event',
        active: tick >= 32 && tick <= 35
      },
      {
        id: 'ev-done',
        label: 'Fire Extinguished • Mission Complete',
        sub: 'ASTRAFORGE AMC-01 Safe',
        position: [70, 22, 42],
        kind: 'event',
        active: tick >= 35
      }
    ];

    const buildingLabels: FloatingCalloutSpec[] = [
      {
        id: 'bld-lab',
        label: 'Thermal Lab 201',
        sub: 'Fire Origin',
        position: [18, 9.4, 10],
        kind: 'building',
        active: true
      },
      {
        id: 'bld-srv',
        label: 'Server Room 202',
        sub: 'Protected Wing',
        position: [50, 9.4, 10],
        kind: 'building',
        active: true
      },
      {
        id: 'bld-exit',
        label: 'Stair-A Exit',
        sub: 'Primary Egress',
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
            <div className="pointer-events-none flex flex-col items-center">
              <div className="whitespace-nowrap rounded border border-amber-400/90 bg-[#090b10]/90 px-2.5 py-1 text-center shadow-lg backdrop-blur-sm">
                <div className="font-mono text-[10px] font-bold uppercase tracking-wider text-amber-300">
                  {c.label}
                </div>
                <div className="text-[9px] text-fv-text">{c.sub}</div>
              </div>
              <div className="h-2.5 w-0.5 bg-amber-400/90" />
              <div className="h-1.5 w-1.5 rotate-45 border-b border-r border-amber-400 bg-amber-400" />
            </div>
          ) : (
            <div className="pointer-events-none whitespace-nowrap rounded border border-white/20 bg-[#0b0d12]/75 px-1.5 py-0.5 font-mono text-[9px] text-fv-muted backdrop-blur-sm">
              {c.label}
            </div>
          )}
        </Html>
      ))}
    </group>
  );
});
