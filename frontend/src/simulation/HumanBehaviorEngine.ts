import type { BuildingModel, Point3D } from '../types/snapshot';
import type {
  BaselineFactoryState,
  FactoryPersonnelActor,
  FactoryVehicleActor
} from './BaselineFactoryLifeEngine';

export type HumanIntentPhase =
  | 'NormalDuty'
  | 'HearingAlarm'
  | 'RallyingCoworkers'
  | 'EmergencyStop'
  | 'MachineShutdown'
  | 'AssistingCoworker'
  | 'FollowingSecurity'
  | 'LockingRestrictedAreas'
  | 'GuidingOccupants'
  | 'CheckingAssignedZone'
  | 'ReportingTrappedOccupant'
  | 'ClosingFireDoors'
  | 'EvacuatingToExit'
  | 'MusterPointHeadcount'
  | 'AwaitingInstructions';

export interface HumanBehaviorSummary {
  readonly alarmTriggered: boolean;
  readonly eStopConfirmed: boolean;
  readonly musterHeadcount: number;
  readonly totalPersonnel: number;
  readonly evacuatingCount: number;
  readonly fireDoorsClosed: boolean;
}

export interface HumanBehaviorState {
  readonly factoryState: BaselineFactoryState;
  readonly intents: Readonly<Record<string, HumanIntentPhase>>;
  readonly summary: HumanBehaviorSummary;
}

const MUSTER_ZONE = { x: 154, y: -0.1, z: -12 };

function lerpPoint(a: Point3D, b: Point3D, t: number): Point3D {
  const clamped = Math.max(0, Math.min(1, t));
  return {
    x: Number((a.x + (b.x - a.x) * clamped).toFixed(2)),
    y: Number((a.y + (b.y - a.y) * clamped).toFixed(2)),
    z: Number((a.z + (b.z - a.z) * clamped).toFixed(2))
  };
}

function getMusterSlot(index: number): Point3D {
  const col = index % 4;
  const row = Math.floor(index / 4);
  return {
    x: MUSTER_ZONE.x - 3 + col * 2.1,
    y: MUSTER_ZONE.y,
    z: MUSTER_ZONE.z - 2 + row * 2.2
  };
}

function computeActorEmergencyBehavior(
  actor: FactoryPersonnelActor,
  index: number,
  tick: number
): { updated: FactoryPersonnelActor; intent: HumanIntentPhase; atMuster: boolean } {
  const musterPos = getMusterSlot(index);
  const exitDoorPos: Point3D = { x: 138, y: 0.05, z: 18 };
  const stairAPos: Point3D = { x: 108, y: actor.position.y, z: 36.2 };

  // Office Staff (Receptionist, ControlOp)
  if (actor.role === 'Reception' || actor.role === 'ControlOperator') {
    if (tick === 11) {
      return {
        updated: {
          ...actor,
          job: 'Hear alarm & look around lobby',
          destination: 'Lobby Desk',
          status: 'OnDuty'
        },
        intent: 'HearingAlarm',
        atMuster: false
      };
    }
    if (tick <= 13) {
      return {
        updated: {
          ...actor,
          job: 'Collecting nearby office coworkers',
          destination: 'North Exit Corridor',
          status: 'InTransit'
        },
        intent: 'RallyingCoworkers',
        atMuster: false
      };
    }
    if (tick < 22) {
      const t = (tick - 14) / 8;
      const pos = lerpPoint(actor.position, musterPos, t);
      return {
        updated: {
          ...actor,
          position: pos,
          floorId: 1,
          job: 'Walking to North Safe Exit → Muster A',
          destination: 'Muster Zone A',
          status: 'InTransit'
        },
        intent: 'EvacuatingToExit',
        atMuster: false
      };
    }
    return {
      updated: {
        ...actor,
        position: musterPos,
        floorId: 1,
        job: 'Completed evacuation • Shift headcount',
        destination: 'Muster Zone A (Accounted)',
        status: 'OnDuty'
      },
      intent: 'MusterPointHeadcount',
      atMuster: true
    };
  }

  // Visitors
  if (actor.role === 'Visitor') {
    if (tick <= 14) {
      const secPos: Point3D = { x: 30, y: 0.02, z: 30 };
      return {
        updated: {
          ...actor,
          position: lerpPoint(actor.position, secPos, (tick - 11) / 3),
          job: 'Following Security-Alpha escort',
          destination: 'South-East Safe Exit',
          status: 'Escorted'
        },
        intent: 'FollowingSecurity',
        atMuster: false
      };
    }
    if (tick < 20) {
      return {
        updated: {
          ...actor,
          position: lerpPoint(exitDoorPos, musterPos, (tick - 15) / 5),
          floorId: 1,
          job: 'Exiting building under escort',
          destination: 'Muster Zone A',
          status: 'Escorted'
        },
        intent: 'EvacuatingToExit',
        atMuster: false
      };
    }
    return {
      updated: {
        ...actor,
        position: musterPos,
        floorId: 1,
        job: 'Awaiting incident commander instructions',
        destination: 'Muster Zone A',
        status: 'Escorted'
      },
      intent: 'AwaitingInstructions',
      atMuster: true
    };
  }

  // Security
  if (actor.role === 'Security') {
    if (tick <= 14) {
      return {
        updated: {
          ...actor,
          job: 'Locking restricted R&D & electrical doors',
          destination: 'Security Checkpoint 102',
          status: 'OnDuty'
        },
        intent: 'LockingRestrictedAreas',
        atMuster: false
      };
    }
    if (tick <= 21) {
      const guidePos = lerpPoint({ x: 34, y: 0.02, z: 40 }, exitDoorPos, (tick - 15) / 6);
      return {
        updated: {
          ...actor,
          position: guidePos,
          floorId: 1,
          job: 'Guiding occupants & visitors to Exit E2',
          destination: 'East Safe Exit',
          status: 'InTransit'
        },
        intent: 'GuidingOccupants',
        atMuster: false
      };
    }
    return {
      updated: {
        ...actor,
        position: { x: 144, y: -0.1, z: -6 },
        floorId: 1,
        job: 'Communicating headcount to Command Center',
        destination: 'Muster Perimeter Post',
        status: 'OnDuty'
      },
      intent: 'MusterPointHeadcount',
      atMuster: true
    };
  }

  // Fire Warden (Inspector-01)
  if (actor.role === 'Inspector') {
    if (tick <= 16) {
      return {
        updated: {
          ...actor,
          job: 'Checking assigned Level 1 production zone',
          destination: 'Floor 2 Spine Sweep',
          status: 'Inspecting'
        },
        intent: 'CheckingAssignedZone',
        atMuster: false
      };
    }
    if (tick <= 20) {
      return {
        updated: {
          ...actor,
          job: 'Reporting trapped Occupant-01 in Lab 201',
          destination: 'Command Radio Report',
          status: 'Inspecting'
        },
        intent: 'ReportingTrappedOccupant',
        atMuster: false
      };
    }
    if (tick <= 24) {
      return {
        updated: {
          ...actor,
          position: lerpPoint(stairAPos, exitDoorPos, (tick - 21) / 3),
          floorId: 1,
          job: 'Closing Stair-B & Line B fire doors',
          destination: 'Fire Door Sector B',
          status: 'OnDuty'
        },
        intent: 'ClosingFireDoors',
        atMuster: false
      };
    }
    return {
      updated: {
        ...actor,
        position: musterPos,
        floorId: 1,
        job: 'Zone sweep complete • Logged at Muster A',
        destination: 'Muster Zone A (Warden)',
        status: 'OnDuty'
      },
      intent: 'MusterPointHeadcount',
      atMuster: true
    };
  }

  // Factory Operators (Engineer, AssemblyWorker, WarehouseWorker, Maintenance, Researcher)
  if (tick <= 12) {
    return {
      updated: {
        ...actor,
        job: 'Pressing local Emergency Stop (E-Stop)',
        destination: actor.department,
        status: 'OnDuty'
      },
      intent: 'EmergencyStop',
      atMuster: false
    };
  }
  if (tick <= 14) {
    return {
      updated: {
        ...actor,
        job: 'Confirming machine & power isolation shutdown',
        destination: actor.department,
        status: 'OnDuty'
      },
      intent: 'MachineShutdown',
      atMuster: false
    };
  }
  if (tick <= 17) {
    return {
      updated: {
        ...actor,
        job: 'Assisting nearby coworker to Stair-A egress',
        destination: 'Stair-A Egress',
        status: 'InTransit'
      },
      intent: 'AssistingCoworker',
      atMuster: false
    };
  }
  if (tick < 26) {
    const t = (tick - 18) / 8;
    const pos = lerpPoint(stairAPos, musterPos, t);
    return {
      updated: {
        ...actor,
        position: pos,
        floorId: t > 0.45 ? 1 : actor.floorId,
        job: 'Evacuating via Stair-A → Muster Zone A',
        destination: 'Muster Zone A',
        status: 'InTransit'
      },
      intent: 'EvacuatingToExit',
      atMuster: false
    };
  }
  return {
    updated: {
      ...actor,
      position: musterPos,
      floorId: 1,
      job: 'Evacuated & accounted in shift headcount',
      destination: 'Muster Zone A (Accounted)',
      status: 'OnDuty'
    },
    intent: 'MusterPointHeadcount',
    atMuster: true
  };
}

export function computeHumanBehaviorState(
  tick: number,
  _building: BuildingModel,
  baseline: BaselineFactoryState
): HumanBehaviorState {
  const alarmTriggered = tick >= 11;
  const intents: Record<string, HumanIntentPhase> = {};

  if (!alarmTriggered) {
    for (const p of baseline.personnel) {
      intents[p.id] = 'NormalDuty';
    }
    return {
      factoryState: baseline,
      intents,
      summary: {
        alarmTriggered: false,
        eStopConfirmed: false,
        musterHeadcount: 0,
        totalPersonnel: baseline.personnel.length,
        evacuatingCount: 0,
        fireDoorsClosed: false
      }
    };
  }

  let musterHeadcount = 0;
  let evacuatingCount = 0;
  const personnel: FactoryPersonnelActor[] = baseline.personnel.map((actor, idx) => {
    const res = computeActorEmergencyBehavior(actor, idx, tick);
    intents[actor.id] = res.intent;
    if (res.atMuster) {
      musterHeadcount += 1;
    } else {
      evacuatingCount += 1;
    }
    return res.updated;
  });

  // Halt AGVs/Forklifts safely once Emergency Mode (tick >= 12) activates
  const vehicles: FactoryVehicleActor[] = baseline.vehicles.map((v) =>
    tick >= 12
      ? {
          ...v,
          job: 'E-Stop Yield • Aisle cleared for egress',
          status: 'Delivering'
        }
      : v
  );

  return {
    factoryState: {
      ...baseline,
      personnel,
      vehicles,
      metrics: {
        ...baseline.metrics,
        shiftLabel: tick >= 12 ? 'Emergency Evacuation • E-Stop' : baseline.metrics.shiftLabel,
        powerDrawKw: tick >= 14 ? 420 : baseline.metrics.powerDrawKw
      }
    },
    intents,
    summary: {
      alarmTriggered: true,
      eStopConfirmed: tick >= 13,
      musterHeadcount,
      totalPersonnel: personnel.length,
      evacuatingCount,
      fireDoorsClosed: tick >= 21
    }
  };
}
