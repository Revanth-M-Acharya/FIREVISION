import type { DigitalTwinSnapshot } from '../types/snapshot';

export interface QnxIncomingEvent {
  readonly id: string;
  readonly timestamp: string;
  readonly source: string;
  readonly category:
    | 'Smoke'
    | 'Temperature'
    | 'ThermalCamera'
    | 'Gas'
    | 'Occupancy'
    | 'Door'
    | 'EmergencyButton'
    | 'Power'
    | 'Battery';
  readonly message: string;
  readonly confidencePct: number;
  readonly severity: 'Normal' | 'Alert' | 'Warning' | 'Critical';
}

export interface QnxFusionChannel {
  readonly channel: 'Smoke' | 'Temperature' | 'Camera' | 'Occupancy' | 'Thermal';
  readonly valueLabel: string;
  readonly confidencePct: number;
  readonly weightPct: number;
}

export interface QnxRiskSummary {
  readonly hazardLevel: 'Nominal' | 'Elevated' | 'High' | 'Critical' | 'Contained';
  readonly criticalZones: readonly string[];
  readonly safeZones: readonly string[];
  readonly smokePrediction: string;
  readonly firePrediction: string;
  readonly blockedCorridors: readonly string[];
  readonly estimatedCasualties: number;
}

export interface QnxDecisionCard {
  readonly id: string;
  readonly decision: string;
  readonly reason: string;
  readonly confidencePct: number;
  readonly category: string;
  readonly status: 'Active' | 'Executed' | 'Standby';
}

export interface QnxTaskAssignment {
  readonly id: string;
  readonly unitType: 'Robot' | 'Firefighter' | 'Evacuation' | 'Medical' | 'Police';
  readonly unitName: string;
  readonly assignment: string;
  readonly targetZone: string;
  readonly state: 'Standby' | 'EnRoute' | 'Executing' | 'Completed';
}

export interface QnxTimelineEntry {
  readonly timestamp: string;
  readonly label: string;
  readonly detail: string;
  readonly severity: 'Normal' | 'Alert' | 'Critical' | 'Success';
}

export interface QnxSystemHealth {
  readonly cpuPct: number;
  readonly memoryMb: number;
  readonly latencyMs: number;
  readonly schedulingPolicy: string;
  readonly activeTasks: number;
  readonly sensorHealthPct: number;
  readonly commLink: string;
  readonly faultTolerance: string;
  readonly failoverStatus: string;
  readonly rtDeadlinesMetPct: number;
}

export interface QnxOrchestrationState {
  readonly tick: number;
  readonly modeLabel: string;
  readonly incomingEvents: readonly QnxIncomingEvent[];
  readonly fusionChannels: readonly QnxFusionChannel[];
  readonly fusedWorldConfidencePct: number;
  readonly risk: QnxRiskSummary;
  readonly decisions: readonly QnxDecisionCard[];
  readonly tasks: readonly QnxTaskAssignment[];
  readonly timeline: readonly QnxTimelineEntry[];
  readonly systemHealth: QnxSystemHealth;
}

function fmtTs(tick: number): string {
  const mm = String(Math.floor(tick / 60)).padStart(2, '0');
  const ss = String(tick % 60).padStart(2, '0');
  return `${mm}:${ss}`;
}

/**
 * Deterministic presentation selector producing the live QNX ORCHESTRATION CORE
 * console state synchronized to the active simulation tick and DigitalTwinSnapshot.
 */
export function computeQnxOrchestrationState(snapshot: DigitalTwinSnapshot): QnxOrchestrationState {
  const tick = snapshot.tick;
  const trappedCount = snapshot.occupants.filter((o) => o.trapped).length;
  const maxTemp = snapshot.sensors.reduce((acc, s) => Math.max(acc, s.value), 22);
  const fireActive = tick >= 4 && tick < 34;

  const modeLabel =
    tick < 3
      ? 'BASELINE MONITORING'
      : tick < 8
        ? 'MULTI-SENSOR FUSION'
        : tick < 30
          ? 'QNX DETERMINISTIC TAKEOVER'
          : 'RECOVERY & VERIFICATION';

  const incomingEvents: QnxIncomingEvent[] = [
    {
      id: 'ev-smk',
      timestamp: fmtTs(Math.max(1, Math.min(tick, 4))),
      source: 'SMK-201',
      category: 'Smoke',
      message:
        tick >= 4
          ? 'Particulate optical density rising (+38% / min)'
          : 'Clean air baseline (0.02 obs/m)',
      confidencePct: tick >= 4 ? 97 : 99,
      severity: tick >= 8 ? 'Critical' : tick >= 4 ? 'Warning' : 'Normal'
    },
    {
      id: 'ev-thm',
      timestamp: fmtTs(Math.max(1, Math.min(tick, 3))),
      source: 'THM-201',
      category: 'Temperature',
      message:
        tick >= 3
          ? `Thermal rise +14.2°C/s (Peak ${Math.round(maxTemp)}°C)`
          : 'Ambient 21.4°C nominal',
      confidencePct: tick >= 5 ? 98 : 94,
      severity: tick >= 6 ? 'Critical' : tick >= 3 ? 'Alert' : 'Normal'
    },
    {
      id: 'ev-cam',
      timestamp: fmtTs(Math.max(1, Math.min(tick, 5))),
      source: 'IR-CAM-201',
      category: 'ThermalCamera',
      message:
        tick >= 5
          ? 'Open flame signature verified in Battery/Thermal Cell'
          : 'No open flame signature',
      confidencePct: tick >= 8 ? 99 : 95,
      severity: tick >= 5 ? 'Critical' : 'Normal'
    },
    {
      id: 'ev-gas',
      timestamp: fmtTs(Math.max(1, Math.min(tick, 6))),
      source: 'GAS-201',
      category: 'Gas',
      message:
        tick >= 6 ? 'CO 410 ppm / HF electrolyte off-gas detected' : 'Zero toxic off-gassing',
      confidencePct: 96,
      severity: tick >= 6 ? 'Critical' : 'Normal'
    },
    {
      id: 'ev-occ',
      timestamp: fmtTs(Math.max(1, Math.min(tick, 6))),
      source: 'OCC-VIS-1',
      category: 'Occupancy',
      message: `${snapshot.occupants.length} occupants tracked (${trappedCount} trapped)`,
      confidencePct: 95,
      severity: trappedCount > 0 && tick >= 6 ? 'Warning' : 'Normal'
    },
    {
      id: 'ev-door',
      timestamp: fmtTs(Math.max(1, Math.min(tick, 12))),
      source: 'FD-12 / LAB-201',
      category: 'Door',
      message:
        tick >= 12
          ? 'Fire Door FD-12 magnetic lock sealed'
          : 'Corridor fire doors latched open (egress ready)',
      confidencePct: 99,
      severity: tick >= 12 ? 'Alert' : 'Normal'
    },
    {
      id: 'ev-btn',
      timestamp: fmtTs(Math.max(1, Math.min(tick, 9))),
      source: 'MCP-1B',
      category: 'EmergencyButton',
      message: tick >= 9 ? 'Manual pull station activated (Level 1 East)' : 'Pull stations armed',
      confidencePct: 100,
      severity: tick >= 9 ? 'Critical' : 'Normal'
    },
    {
      id: 'ev-pwr',
      timestamp: fmtTs(Math.max(1, Math.min(tick, 10))),
      source: '480V-BUS-Z1',
      category: 'Power',
      message:
        tick >= 10 && tick < 34
          ? 'Zone-1 480V robotics bus isolated via E-Stop'
          : '480V production bus energized',
      confidencePct: 100,
      severity: tick >= 10 && tick < 34 ? 'Alert' : 'Normal'
    },
    {
      id: 'ev-bms',
      timestamp: fmtTs(Math.max(1, Math.min(tick, 4))),
      source: 'BMS-203',
      category: 'Battery',
      message:
        tick >= 4
          ? 'Cell rack B4 thermal runaway precursor (382°C)'
          : 'Battery racks nominal (26.1°C)',
      confidencePct: 98,
      severity: tick >= 4 ? 'Critical' : 'Normal'
    }
  ];

  const fusionChannels: QnxFusionChannel[] = [
    {
      channel: 'Smoke',
      valueLabel: tick >= 6 ? 'Dense Plume' : tick >= 4 ? 'Rising' : 'Clear',
      confidencePct: tick >= 6 ? 98 : 94,
      weightPct: 24
    },
    {
      channel: 'Temperature',
      valueLabel: `${Math.round(maxTemp)}°C`,
      confidencePct: tick >= 5 ? 99 : 96,
      weightPct: 24
    },
    {
      channel: 'Camera',
      valueLabel: tick >= 5 ? 'Flame Verified' : 'Nominal',
      confidencePct: tick >= 8 ? 99 : 95,
      weightPct: 22
    },
    {
      channel: 'Occupancy',
      valueLabel: `${snapshot.occupants.length} Tracked`,
      confidencePct: 95,
      weightPct: 15
    },
    {
      channel: 'Thermal',
      valueLabel: tick >= 4 ? 'Runaway Gradient' : 'Balanced',
      confidencePct: tick >= 6 ? 98 : 93,
      weightPct: 15
    }
  ];

  const fusedWorldConfidencePct = tick >= 8 ? 99 : tick >= 4 ? 93 : 98;

  const risk: QnxRiskSummary = {
    hazardLevel:
      tick >= 34
        ? 'Contained'
        : tick >= 12
          ? 'Critical'
          : tick >= 6
            ? 'High'
            : tick >= 3
              ? 'Elevated'
              : 'Nominal',
    criticalZones:
      tick >= 4 && tick < 34
        ? ['Thermal Lab 201', 'Server 202 Exposure', '1F North Corridor']
        : ['None (Cleared)'],
    safeZones: ['Stair-A West Core', 'Stair-B Pressurized (+35 Pa)', 'Muster Zone A (South)'],
    smokePrediction:
      tick >= 16 && tick < 32
        ? '1F-Spine contamination peak; Stair-B sealed at +35 Pa'
        : tick >= 6 && tick < 16
          ? 'Corridor B contamination projected in 42 seconds'
          : 'Smoke cleared via automated roof exhaust',
    firePrediction:
      tick >= 8 && tick < 24
        ? 'Flashover risk in Lab 201 within 95s without deluge'
        : tick >= 24 && tick < 34
          ? 'HRR decaying under twin hose + deluge suppression'
          : 'Zero active hotspots',
    blockedCorridors: tick >= 12 && tick < 33 ? ['Lab 201 North Portal', '1F-Spine Mid-Link'] : [],
    estimatedCasualties: tick >= 31 ? 0 : trappedCount
  };

  const allDecisions: QnxDecisionCard[] = [
    {
      id: 'dec-fd12',
      decision: 'Close Fire Door FD-12',
      reason: 'Smoke prediction indicates corridor contamination within 42 seconds.',
      confidencePct: 98,
      category: 'Compartmentation',
      status: tick >= 12 ? 'Executed' : 'Active'
    },
    {
      id: 'dec-lithium',
      decision: 'Battery Lab Identified — High Lithium Fire Risk',
      reason: 'BMS-203 + IR-CAM-201 confirmed electrolyte pyrolysis in Cell Rack B4.',
      confidencePct: 99,
      category: 'Hazard Classification',
      status: tick >= 5 ? 'Executed' : 'Standby'
    },
    {
      id: 'dec-zone-iso',
      decision: 'Activate Zone-1 Isolation & Lock Air Handling',
      reason: 'Prevent HVAC recirculation of toxic HF/CO smoke to Level 2 Clean Labs.',
      confidencePct: 99,
      category: 'HVAC & Power',
      status: tick >= 9 ? 'Executed' : 'Standby'
    },
    {
      id: 'dec-elev',
      decision: 'Prevent Elevator Usage & Recall Fire Lift',
      reason: 'Shaft stack-effect risk detected; Phase I recall to Ground Staging.',
      confidencePct: 100,
      category: 'Vertical Egress',
      status: tick >= 9 ? 'Executed' : 'Standby'
    },
    {
      id: 'dec-stair',
      decision: 'Evacuate East Corridor First & Reserve West Staircase',
      reason: 'Reduce corridor bottleneck congestion and keep Stair-A clear for E1-LEAD.',
      confidencePct: 96,
      category: 'Route Optimization',
      status: tick >= 11 ? 'Executed' : 'Standby'
    },
    {
      id: 'dec-dispatch',
      decision: 'Dispatch Fire Dept, Drone Scout & Rescue Team Bravo',
      reason: 'Occupant-01 trapped in Thermal Lab 201 with rising CO concentration.',
      confidencePct: 99,
      category: 'Multi-Agency Dispatch',
      status: tick >= 14 ? 'Executed' : 'Standby'
    },
    {
      id: 'dec-flashover',
      decision: 'Start Smoke Extraction & Mitigate Flashover Risk',
      reason: 'Ceiling layer temperature approaching 540°C; deluge + roof fans armed.',
      confidencePct: 97,
      category: 'Suppression',
      status: tick >= 20 ? 'Executed' : 'Standby'
    }
  ];

  const tasks: QnxTaskAssignment[] = [
    {
      id: 'tsk-bot',
      unitType: 'Robot',
      unitName: 'RECON-BOT-01 / DRONE',
      assignment:
        tick >= 30
          ? 'Thermal post-incident hotspot sweep'
          : tick >= 16
            ? 'Thermal Lab 201 thermal/gas reconnaissance'
            : 'Docking bay standby',
      targetZone: 'Thermal Lab 201',
      state: tick >= 34 ? 'Completed' : tick >= 16 ? 'Executing' : 'Standby'
    },
    {
      id: 'tsk-ff',
      unitType: 'Firefighter',
      unitName: 'E1-LEAD & E1-RESCUE',
      assignment:
        tick >= 28
          ? 'Extract Occupant-01 & knock down Class-B/Li-ion seat'
          : tick >= 14
            ? 'Advance Stair-B pressurized airlock with TIC'
            : 'En route from Station 4',
      targetZone: 'Level 1 • Stair-B → Lab 201',
      state:
        tick >= 34 ? 'Completed' : tick >= 18 ? 'Executing' : tick >= 14 ? 'EnRoute' : 'Standby'
    },
    {
      id: 'tsk-evac',
      unitType: 'Evacuation',
      unitName: 'FLOOR-1 EVAC WARDENS',
      assignment:
        tick >= 16
          ? 'Reroute workers around blocked 1F-Spine to Stair-A & East Exit'
          : 'Shift operations nominal',
      targetZone: 'Muster Zone A (South)',
      state: tick >= 28 ? 'Completed' : tick >= 10 ? 'Executing' : 'Standby'
    },
    {
      id: 'tsk-med',
      unitType: 'Medical',
      unitName: 'EMS-MEDIC-01',
      assignment:
        tick >= 30
          ? 'Smoke inhalation triage & oxygen therapy for Occupant-01'
          : 'Stage ALS trauma bay at South Gate',
      targetZone: 'South Staging Pad',
      state:
        tick >= 34 ? 'Completed' : tick >= 20 ? 'Executing' : tick >= 14 ? 'EnRoute' : 'Standby'
    },
    {
      id: 'tsk-pol',
      unitType: 'Police',
      unitName: 'POLICE-PERIM-01',
      assignment:
        tick >= 14
          ? 'Clear SW security gate & hold perimeter for fire apparatus'
          : 'Normal gate security',
      targetZone: 'SW Access Road',
      state: tick >= 14 ? 'Executing' : 'Standby'
    }
  ];

  const fullTimeline: QnxTimelineEntry[] = [
    {
      timestamp: '00:04',
      label: 'Smoke detected',
      detail: 'SMK-201 optical density threshold',
      severity: 'Alert'
    },
    {
      timestamp: '00:05',
      label: 'Camera verified flames',
      detail: 'IR-CAM-201 Cell Rack B4',
      severity: 'Critical'
    },
    {
      timestamp: '00:06',
      label: 'Occupancy estimated',
      detail: `${snapshot.occupants.length} tracked; 1 trapped`,
      severity: 'Alert'
    },
    {
      timestamp: '00:07',
      label: 'QNX fused data',
      detail: '99% multi-modal world model',
      severity: 'Alert'
    },
    {
      timestamp: '00:08',
      label: 'Fire confirmed',
      detail: 'High Lithium Fire Risk classified',
      severity: 'Critical'
    },
    {
      timestamp: '00:09',
      label: 'Alarm activated',
      detail: 'Voice evac + HVAC lock + E-Stop',
      severity: 'Critical'
    },
    {
      timestamp: '00:11',
      label: 'Exit optimization completed',
      detail: 'West Staircase reserved for crew',
      severity: 'Success'
    },
    {
      timestamp: '00:12',
      label: 'Rescue Team Alpha dispatched',
      detail: 'FD-12 sealed; E1-RESCUE deployed',
      severity: 'Alert'
    },
    {
      timestamp: '00:15',
      label: 'Corridor B blocked',
      detail: 'Thermal >85%; A* bypass computed',
      severity: 'Critical'
    },
    {
      timestamp: '00:16',
      label: 'Rerouting civilians',
      detail: 'Green floor guides → Stair-A egress',
      severity: 'Success'
    },
    {
      timestamp: '00:24',
      label: 'Suppression active',
      detail: 'Deluge + twin hoselines knocking down HRR',
      severity: 'Success'
    },
    {
      timestamp: '00:31',
      label: 'Victim rescued',
      detail: 'Occupant-01 handed to EMS-MEDIC-01',
      severity: 'Success'
    },
    {
      timestamp: '00:36',
      label: 'Recovery verified',
      detail: 'Zero hotspots; 480V bus restored',
      severity: 'Success'
    }
  ];

  const timeline = fullTimeline.filter((t) => {
    const sec = Number(t.timestamp.split(':')[1] ?? 0);
    return sec <= Math.max(4, tick);
  });

  const systemHealth: QnxSystemHealth = {
    cpuPct: fireActive ? 34 : 18,
    memoryMb: fireActive ? 412 : 348,
    latencyMs: fireActive ? 1.8 : 1.1,
    schedulingPolicy: 'QNX FIFO-RT (250 Hz)',
    activeTasks: tasks.filter((t) => t.state === 'Executing' || t.state === 'EnRoute').length + 4,
    sensorHealthPct: tick >= 28 && tick < 34 ? 92 : 100,
    commLink: 'Dual-Redundant Ethernet + 5G',
    faultTolerance: '2oo3 Sensor Voting Active',
    failoverStatus: 'Hot-Standby Node B Armed',
    rtDeadlinesMetPct: 100
  };

  return {
    tick,
    modeLabel,
    incomingEvents,
    fusionChannels,
    fusedWorldConfidencePct,
    risk,
    decisions: allDecisions,
    tasks,
    timeline,
    systemHealth
  };
}
