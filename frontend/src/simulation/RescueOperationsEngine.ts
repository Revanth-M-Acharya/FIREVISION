import type { DigitalTwinSnapshot, MissionItem, OccupantState, Point3D } from '../types/snapshot';

export type VictimLifecycleStage =
  | 'Unknown'
  | 'Detected'
  | 'Located'
  | 'Assigned'
  | 'Reached'
  | 'Treated'
  | 'Evacuated'
  | 'HospitalTransfer';

export interface VictimRescueRecord {
  readonly occupantId: number;
  readonly label: string;
  readonly stage: VictimLifecycleStage;
  readonly assignedUnit: string;
  readonly etaOrStatus: string;
}

export interface RescueOperationsState {
  readonly tick: number;
  readonly effectiveOccupants: readonly OccupantState[];
  readonly effectiveMissions: readonly MissionItem[];
  readonly victimRecords: readonly VictimRescueRecord[];
  readonly rescuedCount: number;
  readonly hospitalTransferCount: number;
}

function getOccupant01Lifecycle(tick: number): {
  stage: VictimLifecycleStage;
  pos: Point3D;
  floorId: number;
  roomId: number;
  bucket: OccupantState['bucket'];
  trapped: boolean;
} {
  if (tick < 2) {
    return {
      stage: 'Unknown',
      pos: { x: 24, y: 6.9, z: 22 },
      floorId: 2,
      roomId: 201,
      bucket: 'Missing',
      trapped: true
    };
  }
  if (tick < 4) {
    return {
      stage: 'Detected',
      pos: { x: 24, y: 6.9, z: 22 },
      floorId: 2,
      roomId: 201,
      bucket: 'Trapped',
      trapped: true
    };
  }
  if (tick < 6) {
    return {
      stage: 'Located',
      pos: { x: 24, y: 6.9, z: 22 },
      floorId: 2,
      roomId: 201,
      bucket: 'Trapped',
      trapped: true
    };
  }
  if (tick < 22) {
    return {
      stage: 'Assigned',
      pos: { x: 24, y: 6.9, z: 22 },
      floorId: 2,
      roomId: 201,
      bucket: 'Trapped',
      trapped: true
    };
  }
  if (tick < 27) {
    return {
      stage: 'Reached',
      pos: { x: 26, y: 6.9, z: 24 },
      floorId: 2,
      roomId: 201,
      bucket: 'Critical',
      trapped: false
    };
  }
  if (tick < 31) {
    return {
      stage: 'Treated',
      pos: { x: 38, y: 6.9, z: 38 },
      floorId: 2,
      roomId: 201,
      bucket: 'High',
      trapped: false
    };
  }
  if (tick < 36) {
    return {
      stage: 'Evacuated',
      pos: { x: 118, y: -0.15, z: 90 },
      floorId: 1,
      roomId: 101,
      bucket: 'AlreadyRescued',
      trapped: false
    };
  }
  return {
    stage: 'HospitalTransfer',
    pos: { x: 120, y: -0.15, z: 92 },
    floorId: 1,
    roomId: 101,
    bucket: 'AlreadyRescued',
    trapped: false
  };
}

export function computeRescueOperationsState(snapshot: DigitalTwinSnapshot): RescueOperationsState {
  const tick = snapshot.tick;
  const phase = Math.min(1, tick / 35);
  const occ1 = getOccupant01Lifecycle(tick);

  const victimRecords: VictimRescueRecord[] = [];
  const effectiveOccupants: OccupantState[] = snapshot.occupants.map((occ) => {
    if (occ.id === 1) {
      victimRecords.push({
        occupantId: occ.id,
        label: 'Occupant-01 (Lab 201)',
        stage: occ1.stage,
        assignedUnit: 'E1-RESCUE / EMS-MEDIC-01',
        etaOrStatus: occ1.stage === 'HospitalTransfer' ? 'En route MetroTrauma' : occ1.stage
      });
      return {
        ...occ,
        position: occ1.pos,
        floorId: occ1.floorId,
        roomId: occ1.roomId,
        bucket: occ1.bucket,
        trapped: occ1.trapped,
        survivability:
          occ1.stage === 'Evacuated' || occ1.stage === 'HospitalTransfer' ? 0.92 : occ.survivability
      };
    }

    if (occ.id === 2) {
      const stage: VictimLifecycleStage =
        tick >= 34 ? 'Evacuated' : tick >= 25 ? 'Reached' : tick >= 12 ? 'Assigned' : 'Located';
      victimRecords.push({
        occupantId: occ.id,
        label: 'Occupant-02 (Server 202)',
        stage,
        assignedUnit: 'E1-LEAD',
        etaOrStatus: stage
      });
      return tick >= 34
        ? { ...occ, position: { x: 148, y: -0.1, z: -10 }, floorId: 1, bucket: 'AlreadyRescued' }
        : occ;
    }

    if (occ.id === 4) {
      const stage: VictimLifecycleStage =
        tick >= 32 ? 'Treated' : tick >= 24 ? 'Reached' : tick >= 10 ? 'Assigned' : 'Unknown';
      victimRecords.push({
        occupantId: occ.id,
        label: 'Occupant-04 (Med Bay 301)',
        stage,
        assignedUnit: 'L2-VENT',
        etaOrStatus: stage
      });
      return occ;
    }

    const stage: VictimLifecycleStage =
      occ.bucket === 'AlreadySafe' || occ.bucket === 'AlreadyRescued' ? 'Evacuated' : 'Located';
    victimRecords.push({
      occupantId: occ.id,
      label: occ.label,
      stage,
      assignedUnit: 'Warden / Egress',
      etaOrStatus: stage
    });
    return occ;
  });

  const effectiveMissions: MissionItem[] = snapshot.missions.map((m) => {
    if (m.id === 3) {
      return {
        ...m,
        status: tick >= 28 ? 'Completed' : 'Executing',
        progressRatio: Number(Math.min(1, 0.3 + 0.7 * phase).toFixed(2))
      };
    }
    if (m.id === 4) {
      return {
        ...m,
        status: tick >= 33 ? 'Completed' : tick >= 10 ? 'Executing' : m.status,
        progressRatio: Number(Math.min(1, 0.2 + 0.8 * phase).toFixed(2))
      };
    }
    if (m.id === 6) {
      const medRatio = tick < 31 ? 0 : Math.min(1, (tick - 31) / 8);
      return {
        ...m,
        status: tick >= 36 ? 'Completed' : tick >= 31 ? 'Executing' : 'Queued',
        progressRatio: Number(medRatio.toFixed(2))
      };
    }
    return m;
  });

  const rescuedCount = victimRecords.filter(
    (v) => v.stage === 'Evacuated' || v.stage === 'HospitalTransfer'
  ).length;
  const hospitalTransferCount = victimRecords.filter((v) => v.stage === 'HospitalTransfer').length;

  return {
    tick,
    effectiveOccupants,
    effectiveMissions,
    victimRecords,
    rescuedCount,
    hospitalTransferCount
  };
}
