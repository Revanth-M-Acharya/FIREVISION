import type { DigitalTwinSnapshot, FirefighterState, Point3D } from '../types/snapshot';

export type AgentAgency = 'Fire' | 'Robotics' | 'Medical' | 'Police';

export interface MultiAgentUnit {
  readonly id: string;
  readonly callsign: string;
  readonly agency: AgentAgency;
  readonly assignedTaskId: string;
  readonly roleSummary: string;
  readonly floorId: number;
  readonly position: Point3D;
  readonly status: string;
  readonly replannedAtTick: number | null;
}

export interface MultiAgentResponseState {
  readonly tick: number;
  readonly coordinatedFirefighters: readonly FirefighterState[];
  readonly supportAgents: readonly MultiAgentUnit[];
  readonly allAgents: readonly MultiAgentUnit[];
  readonly replanCount: number;
  readonly duplicatedTaskCount: number;
  readonly minPairwiseSeparationM: number;
}

function dist3D(a: Point3D, b: Point3D): number {
  return Math.hypot(a.x - b.x, a.y - b.y, a.z - b.z);
}

export function computeMultiAgentResponseState(
  snapshot: DigitalTwinSnapshot
): MultiAgentResponseState {
  const tick = snapshot.tick;

  // Coordinate firefighters with collision-free corridor lanes and realistic egress on Exiting
  const coordinatedFirefighters: FirefighterState[] = snapshot.firefighters.map((ff) => {
    if (ff.callsign === 'E1-LEAD') {
      // Advance into Lab 201 until tick 28, then retreat cleanly east along spine corridor
      const pos: Point3D =
        tick <= 28
          ? ff.position
          : {
              x: Number((27 + (tick - 28) * 2.4).toFixed(2)),
              y: 6.9,
              z: 36.2
            };
      return { ...ff, position: pos };
    }
    if (ff.callsign === 'E1-RESCUE') {
      // Escort rescued Occupant-01 toward Stair-B landing once Mission #1 completes (tick >= 33)
      const pos: Point3D =
        tick >= 33
          ? {
              x: Number((31 + (tick - 33) * 3.2).toFixed(2)),
              y: 6.9,
              z: 39.5
            }
          : ff.position;
      return {
        ...ff,
        position: pos,
        state: tick >= 33 ? 'Exiting' : ff.state
      };
    }
    if (ff.callsign === 'RIT-ALPHA') {
      // Stage forward to Ground Stair-B base at tick >= 16 while maintaining separation
      const pos: Point3D = tick >= 16 ? { x: 66, y: 0.1, z: 38 } : ff.position;
      return { ...ff, position: pos };
    }
    return ff;
  });

  // Autonomous Robotics, Medical & Police support agents with unique tasks & spatial separation
  const reconActive = tick >= 14;
  const reconReplanned = tick >= 26;
  const reconPos: Point3D = !reconActive
    ? { x: 84, y: 0.1, z: 18 }
    : reconReplanned
      ? { x: 34, y: 6.9, z: 28 }
      : { x: Number((52 - Math.min(1, (tick - 14) / 10) * 18).toFixed(2)), y: 6.9, z: 28 };

  const supportAgents: MultiAgentUnit[] = [
    {
      id: 'agent-recon-bot-01',
      callsign: 'RECON-BOT-01',
      agency: 'Robotics',
      assignedTaskId: 'TASK-RECON-THERMAL-201',
      roleSummary: reconReplanned
        ? 'Replanned thermal scout holding Lab 201 threshold (GAS-201 fault bypass)'
        : reconActive
          ? 'Autonomous IR/gas scout advancing along Level 1 North Wing'
          : 'Staged in Ground Fire Bay',
      floorId: reconActive ? 2 : 1,
      position: reconPos,
      status: reconReplanned ? 'Replanned • IR Lock' : reconActive ? 'Scouting' : 'Standby',
      replannedAtTick: reconReplanned ? 26 : null
    },
    {
      id: 'agent-ems-01',
      callsign: 'EMS-MEDIC-01',
      agency: 'Medical',
      assignedTaskId: 'TASK-TRIAGE-EMS4',
      roleSummary:
        tick >= 33
          ? 'Receiving Occupant-01 extraction at South ALS Triage Bay'
          : 'Preparing ALS trauma stretcher beside Ambulance 4',
      floorId: 1,
      position: { x: 118, y: -0.15, z: 91 },
      status: tick >= 33 ? 'Treating Casualty' : 'ALS Ready',
      replannedAtTick: null
    },
    {
      id: 'agent-police-01',
      callsign: 'POLICE-PERIM-01',
      agency: 'Police',
      assignedTaskId: 'TASK-CORDON-SW-GATE',
      roleSummary: 'Securing South-West arterial gate & emergency apparatus corridor',
      floorId: 1,
      position: { x: -12, y: -0.18, z: 93 },
      status: tick >= 11 ? 'Cordon Active' : 'Patrol',
      replannedAtTick: null
    }
  ];

  const fireUnits: MultiAgentUnit[] = coordinatedFirefighters.map((ff) => ({
    id: `agent-ff-${ff.id}`,
    callsign: ff.callsign,
    agency: 'Fire',
    assignedTaskId: `TASK-MISSION-${ff.missionId ?? ff.id}`,
    roleSummary: `${ff.state} • SCBA ${ff.scbaPressureBar} bar`,
    floorId: ff.floorId,
    position: ff.position,
    status: ff.state,
    replannedAtTick: ff.callsign === 'L2-VENT' && tick >= 31 ? 31 : null
  }));

  const allAgents = [...fireUnits, ...supportAgents];

  const seenTasks = new Set<string>();
  let duplicatedTaskCount = 0;
  for (const agent of allAgents) {
    if (seenTasks.has(agent.assignedTaskId)) {
      duplicatedTaskCount += 1;
    }
    seenTasks.add(agent.assignedTaskId);
  }

  let minPairwiseSeparationM = 999;
  for (let i = 0; i < allAgents.length; i += 1) {
    for (let j = i + 1; j < allAgents.length; j += 1) {
      const a = allAgents[i];
      const b = allAgents[j];
      if (!a || !b || a.floorId !== b.floorId) continue;
      const d = dist3D(a.position, b.position);
      if (d < minPairwiseSeparationM) {
        minPairwiseSeparationM = d;
      }
    }
  }

  let replanCount = 0;
  if (tick >= 18) replanCount += 1;
  if (tick >= 26) replanCount += 1;
  if (tick >= 31) replanCount += 1;

  return {
    tick,
    coordinatedFirefighters,
    supportAgents,
    allAgents,
    replanCount,
    duplicatedTaskCount,
    minPairwiseSeparationM: Number(minPairwiseSeparationM.toFixed(2))
  };
}
