import { computeDynamicBuildingFireState } from '../../simulation/DynamicBuildingFireEngine';
import { computeMultiAgentResponseState } from '../../simulation/MultiAgentResponseEngine';
import type { DigitalTwinSnapshot, FloorModel, Point2D } from '../../types/snapshot';
import type { FloorNavigatorSummary, TacticalEntity, TacticalSeverity } from './tabletTypes';

function polygonCentroid(boundary: readonly Point2D[]): Point2D {
  if (boundary.length === 0) return { x: 0, y: 0 };
  const sum = boundary.reduce((acc, p) => ({ x: acc.x + p.x, y: acc.y + p.y }), { x: 0, y: 0 });
  return { x: sum.x / boundary.length, y: sum.y / boundary.length };
}

function severityFromHazard(score: number): TacticalSeverity {
  if (score >= 0.7) return 'critical';
  if (score >= 0.35) return 'caution';
  return 'nominal';
}

export interface TabletTacticalData {
  readonly activeFloor: FloorModel;
  readonly floorSummaries: readonly FloorNavigatorSummary[];
  readonly entitiesOnFloor: readonly TacticalEntity[];
  readonly allEntities: readonly TacticalEntity[];
}

export function buildTabletTacticalData(
  snapshot: DigitalTwinSnapshot,
  selectedFloorId: number,
  selectedFirefighterId: number | null,
  selectedRoomId: number | null = null
): TabletTacticalData {
  const activeFloor =
    snapshot.building.floors.find((f) => f.id === selectedFloorId) ?? snapshot.building.floors[0]!;
  const buildingFire = computeDynamicBuildingFireState(snapshot);
  const agents = computeMultiAgentResponseState(snapshot);

  const selectedFf = snapshot.firefighters.find((f) => f.id === selectedFirefighterId) ?? null;
  const selectedRoomObj = snapshot.building.rooms.find((r) => r.id === selectedRoomId) ?? null;

  const allEntities: TacticalEntity[] = [];

  // 1. Rooms
  for (const room of snapshot.building.rooms) {
    const c = polygonCentroid(room.boundary);
    const zone = snapshot.building.zones.find((z) => z.id === room.zoneId);
    const heat = snapshot.heatCells.filter((h) => h.roomId === room.id);
    const maxTemp = heat.reduce((m, h) => Math.max(m, h.temperatureC), 22);
    const hazard = zone?.hazardScore ?? 0;
    allEntities.push({
      id: `room-${room.id}`,
      kind: 'Room',
      name: room.label,
      code: `RM-${room.id}`,
      floorId: room.floorId,
      roomId: room.id,
      x: c.x,
      z: c.y,
      status: zone?.isolated ? 'Isolated' : hazard >= 0.65 ? 'Hazardous' : 'Monitored',
      severity: severityFromHazard(hazard),
      summary: `${room.type} space on Floor ${room.floorId} (${zone?.name ?? 'General Zone'})`,
      details: [
        { label: 'Type', value: room.type },
        { label: 'Zone', value: zone?.name ?? `Zone ${room.zoneId}` },
        { label: 'Peak Temp', value: `${Math.round(maxTemp)} °C` },
        { label: 'Ceiling', value: `${room.ceilingHeightM} m` }
      ]
    });
  }

  // 2. Corridors
  for (const corr of snapshot.building.corridors) {
    const mx = (corr.start.x + corr.end.x) / 2;
    const mz = (corr.start.z + corr.end.z) / 2;
    const smokeNearby = snapshot.smoke.some(
      (s) => s.floorId === corr.floorId && Math.hypot(s.position.x - mx, s.position.z - mz) < 18
    );
    allEntities.push({
      id: `corridor-${corr.id}`,
      kind: 'Corridor',
      name: corr.label,
      code: `COR-${corr.id}`,
      floorId: corr.floorId,
      x: mx,
      z: mz,
      status: smokeNearby ? 'Smoke Marginal' : 'Passable',
      severity: smokeNearby ? 'caution' : 'nominal',
      summary: `${corr.widthM}m circulation corridor on Floor ${corr.floorId}`,
      details: [
        { label: 'Width', value: `${corr.widthM} m` },
        { label: 'Floor', value: `Floor ${corr.floorId}` },
        { label: 'Tenability', value: smokeNearby ? 'Reduced Visibility' : 'Clear' }
      ]
    });
  }

  // 3. Doors (live fire-door lock state from DynamicBuildingFireEngine)
  for (const door of snapshot.building.doors) {
    const isClosed = door.fireRated ? buildingFire.fireDoorsClosed || !door.open : !door.open;
    allEntities.push({
      id: `door-${door.id}`,
      kind: 'Door',
      name: door.fireRated ? `Fire Door D-${door.id}` : `Access Door D-${door.id}`,
      code: `DR-${door.id}`,
      floorId: door.floorId,
      x: door.position.x,
      z: door.position.z,
      status: isClosed ? 'Closed / Sealed' : 'Open',
      severity: door.fireRated && isClosed ? 'caution' : 'nominal',
      disabled: isClosed,
      summary: door.fireRated
        ? '2-hour fire-rated magnetic hold-open portal'
        : 'Standard interior personnel door',
      details: [
        { label: 'Rating', value: door.fireRated ? 'Fire-Rated' : 'Standard' },
        { label: 'Position', value: isClosed ? 'Closed / Sealed' : 'Open' },
        { label: 'Width', value: `${door.widthM} m` }
      ]
    });
  }

  // 4. Staircases
  for (const stair of snapshot.building.staircases) {
    for (const fId of stair.connectedFloors) {
      allEntities.push({
        id: `stair-${stair.id}-f${fId}`,
        kind: 'Stair',
        name: stair.label,
        code: `ST-${stair.id}`,
        floorId: fId,
        x: stair.position.x,
        z: stair.position.y,
        status: buildingFire.pressurizedStairwells ? 'Pressurized (+35 Pa)' : 'Nominal',
        severity: buildingFire.pressurizedStairwells ? 'info' : 'nominal',
        summary: `${stair.enclosed ? 'Enclosed' : 'Open'} egress stairwell serving floors ${stair.connectedFloors.join(', ')}`,
        details: [
          { label: 'Enclosed', value: stair.enclosed ? 'Yes' : 'No' },
          { label: 'Width', value: `${stair.widthM} m` },
          { label: 'Pressure', value: buildingFire.pressurizedStairwells ? '+35 Pa' : '0 Pa' }
        ]
      });
    }
  }

  // 5. Elevators
  for (const elev of snapshot.building.elevators) {
    for (const fId of elev.servedFloors) {
      const recalled = snapshot.tick >= 8;
      allEntities.push({
        id: `elevator-${elev.id}-f${fId}`,
        kind: 'Elevator',
        name: elev.label,
        code: `ELV-${elev.id}`,
        floorId: fId,
        x: elev.position.x,
        z: elev.position.y,
        status: recalled ? 'Disabled (Phase-I Recall)' : 'In Service',
        severity: recalled ? 'caution' : 'nominal',
        disabled: recalled,
        summary: elev.firefighterServiceCapable
          ? 'Phase-II firefighter service capable elevator shaft'
          : 'Passenger lift shaft (Locked during fire alarm)',
        details: [
          { label: 'Phase-I Recall', value: recalled ? 'Ground Lock' : 'Standby' },
          {
            label: 'FF Service',
            value: elev.firefighterServiceCapable ? 'Capable' : 'Restricted'
          },
          { label: 'Cab Size', value: `${elev.cabWidthM}×${elev.cabHeightM}m` }
        ]
      });
    }
  }

  // 6. Exits
  for (const exit of snapshot.building.exits) {
    allEntities.push({
      id: `exit-${exit.id}`,
      kind: 'Exit',
      name: exit.label,
      code: `EX-${exit.id}`,
      floorId: exit.floorId,
      x: exit.position.x,
      z: exit.position.z,
      status: exit.blocked ? 'Blocked' : 'Clear Egress',
      severity: exit.blocked ? 'critical' : 'nominal',
      summary: `Designated egress portal on Floor ${exit.floorId}`,
      details: [
        { label: 'Clearance', value: exit.blocked ? 'Obstructed' : 'Open' },
        { label: 'Width', value: `${exit.widthM} m` }
      ]
    });
  }

  // 7. Fires, Smoke, Gas
  for (const fire of snapshot.fires) {
    allEntities.push({
      id: `fire-${fire.id}`,
      kind: 'Fire',
      name: `Thermal Core F-${fire.id}`,
      code: `FIR-${fire.id}`,
      floorId: fire.floorId,
      roomId: fire.roomId,
      x: fire.position.x,
      z: fire.position.z,
      status: `Active (${Math.round(fire.heatReleaseKw)} kW)`,
      severity: 'critical',
      radiusM: fire.radiusM,
      intensity: fire.intensity,
      summary: `Active combustion cell inside Room ${fire.roomId}`,
      details: [
        { label: 'Heat Release', value: `${Math.round(fire.heatReleaseKw)} kW` },
        { label: 'Intensity', value: `${Math.round(fire.intensity * 100)}%` },
        { label: 'Radius', value: `${fire.radiusM.toFixed(1)} m` }
      ]
    });
  }

  for (const smoke of snapshot.smoke) {
    allEntities.push({
      id: `smoke-${smoke.id}`,
      kind: 'Smoke',
      name: `Smoke Plume S-${smoke.id}`,
      code: `SMK-${smoke.id}`,
      floorId: smoke.floorId,
      roomId: smoke.roomId,
      x: smoke.position.x,
      z: smoke.position.z,
      status: `Opacity ${Math.round(smoke.opacity * 100)}%`,
      severity: smoke.opacity > 0.55 ? 'critical' : 'caution',
      radiusM: smoke.radiusM,
      intensity: smoke.opacity,
      summary: `Volumetric smoke layer spanning ${smoke.radiusM.toFixed(1)}m`,
      details: [
        { label: 'Opacity', value: `${Math.round(smoke.opacity * 100)}%` },
        { label: 'Radius', value: `${smoke.radiusM.toFixed(1)} m` },
        { label: 'Height', value: `${smoke.heightM.toFixed(1)} m` }
      ]
    });
  }

  for (const gas of snapshot.gasClouds) {
    allEntities.push({
      id: `gas-${gas.id}`,
      kind: 'Gas',
      name: `Gas Concentration G-${gas.id}`,
      code: `GAS-${gas.id}`,
      floorId: gas.floorId,
      roomId: gas.roomId,
      x: gas.position.x,
      z: gas.position.z,
      status: `${Math.round(gas.coPpm)} ppm CO`,
      severity: gas.coPpm > 150 ? 'critical' : 'caution',
      radiusM: gas.radiusM,
      intensity: gas.density,
      summary: `Toxic gas pocket inside Room ${gas.roomId}`,
      details: [
        { label: 'CO Level', value: `${Math.round(gas.coPpm)} ppm` },
        { label: 'Density', value: `${Math.round(gas.density * 100)}%` },
        { label: 'Radius', value: `${gas.radiusM.toFixed(1)} m` }
      ]
    });
  }

  // 8. Trained Human Emergency Responders ONLY (Firefighters, HazMat, EMS, Police, Security — NO robots/drones)
  for (const ff of agents.coordinatedFirefighters) {
    allEntities.push({
      id: `ff-${ff.id}`,
      kind: 'Firefighter',
      name: ff.callsign,
      code: ff.callsign,
      floorId: ff.floorId,
      roomId: ff.roomId,
      x: ff.position.x,
      z: ff.position.z,
      status: `${ff.state} • SCBA ${ff.scbaPressureBar} bar`,
      severity: ff.scbaPressureBar < 110 || ff.state === 'EmergencyMayday' ? 'critical' : 'info',
      summary: `Human fire responder ${ff.callsign} assigned to ${ff.missionId ? `Mission #${ff.missionId}` : 'Standby'}`,
      details: [
        { label: 'State', value: ff.state },
        { label: 'SCBA', value: `${ff.scbaPressureBar} bar (${ff.scbaRemainingS}s)` },
        { label: 'Heart Rate', value: `${ff.heartRateBpm} bpm` }
      ]
    });
  }

  // Human HazMat, EMS, Police, and Security personnel markers
  allEntities.push(
    {
      id: 'hazmat-team-01',
      kind: 'HazMat',
      name: 'HAZMAT-01 (Dr. N. Rao)',
      code: 'HZ-1',
      floorId: snapshot.tick >= 18 ? 2 : 1,
      x: 42,
      z: snapshot.tick >= 18 ? 29 : 50,
      status: snapshot.tick >= 18 ? 'Air Sampling & Plume Containment' : 'Staging Level-A Gear',
      severity: 'caution',
      summary: 'Human HazMat specialist monitoring atmospheric toxicity and valves',
      details: [
        { label: 'Team', value: 'HAZMAT TEAM' },
        { label: 'Equipment', value: 'Level-A Suit / PID Meter' }
      ]
    },
    {
      id: 'ems-team-01',
      kind: 'EMS',
      name: 'EMS-MEDIC-01 (S. Kim)',
      code: 'EMS-1',
      floorId: 1,
      x: 118,
      z: 91,
      status: snapshot.tick >= 33 ? 'Treating Extracted Patient' : 'ALS Bay Ready',
      severity: 'info',
      summary: 'Lead ALS paramedic operating Ambulance 4 triage lane',
      details: [
        { label: 'Team', value: 'EMS TEAM' },
        { label: 'Equipment', value: 'ALS Bag / Cardiac Monitor' }
      ]
    },
    {
      id: 'police-unit-01',
      kind: 'Police',
      name: 'POLICE-01 (M. Vance)',
      code: 'PD-1',
      floorId: 1,
      x: 12,
      z: 80,
      status: 'Securing South-West Cordon',
      severity: 'info',
      summary: 'Traffic cordon & emergency apparatus lane patrol',
      details: [{ label: 'Team', value: 'POLICE' }]
    },
    {
      id: 'security-unit-01',
      kind: 'Security',
      name: 'SEC-02 (B. Grant)',
      code: 'SEC-2',
      floorId: 2,
      x: 74,
      z: 34,
      status: snapshot.tick >= 10 ? 'Directing Stair-A Egress' : 'Floor Patrol',
      severity: 'nominal',
      summary: 'Facility fire warden guiding occupant evacuation',
      details: [{ label: 'Team', value: 'SECURITY' }]
    }
  );

  // 9. Civilians / Occupants
  for (const occ of snapshot.occupants) {
    allEntities.push({
      id: `occ-${occ.id}`,
      kind: 'Civilian',
      name: occ.label,
      code: `CIV-${occ.id}`,
      floorId: occ.floorId,
      roomId: occ.roomId,
      x: occ.position.x,
      z: occ.position.z,
      status: occ.trapped ? `TRAPPED (${occ.bucket})` : occ.bucket,
      severity: occ.trapped ? 'critical' : occ.bucket === 'High' ? 'caution' : 'nominal',
      summary: `Tracked personnel inside Room ${occ.roomId}`,
      details: [
        { label: 'Priority', value: occ.bucket },
        { label: 'Survivability', value: `${Math.round(occ.survivability * 100)}%` },
        { label: 'Trapped', value: occ.trapped ? 'YES' : 'No' }
      ]
    });
  }

  // 10. Sensors & Cameras
  for (const s of snapshot.sensors) {
    const isCam = s.kind === 'Camera' || s.kind === 'ThermalCamera';
    allEntities.push({
      id: `sensor-${s.id}`,
      kind: isCam ? 'Camera' : 'Sensor',
      name: s.label,
      code: `SNS-${s.id}`,
      floorId: s.floorId,
      roomId: s.roomId,
      x: s.position.x,
      z: s.position.z,
      status: `${s.health} (${s.value.toFixed(1)} ${s.unit})`,
      severity:
        s.health === 'Offline' || s.health === 'Conflicting'
          ? 'critical'
          : s.health === 'Degraded'
            ? 'caution'
            : 'nominal',
      summary: `${s.kind} telemetry node in Room ${s.roomId}`,
      details: [
        { label: 'Kind', value: s.kind },
        { label: 'Reading', value: `${s.value.toFixed(1)} ${s.unit}` },
        { label: 'Confidence', value: `${Math.round(s.confidence * 100)}%` }
      ]
    });
  }

  // 11. Building MEP & Fire Protection Assets
  for (const spr of buildingFire.sprinklers) {
    allEntities.push({
      id: spr.id,
      kind: 'Sprinkler',
      name: `Wet Sprinkler Zone ${spr.roomId}`,
      code: spr.id.toUpperCase(),
      floorId: spr.floorId,
      roomId: spr.roomId,
      x: spr.position.x,
      z: spr.position.z,
      status: spr.active ? `Discharging (${spr.flowLpm} L/min)` : 'Armed Wet Pipe',
      severity: spr.active ? 'info' : 'nominal',
      summary: `Automatic overhead suppression manifold covering Room ${spr.roomId}`,
      details: [
        { label: 'State', value: spr.active ? 'ACTIVE' : 'Armed' },
        { label: 'Flow Rate', value: `${spr.flowLpm} L/min` }
      ]
    });
  }

  const staticFacilityAssets: readonly TacticalEntity[] = [
    {
      id: 'med-bay-301',
      kind: 'Medical',
      name: 'Medical Bay 301 Triage',
      code: 'MED-301',
      floorId: 3,
      x: 24,
      z: 22,
      status: snapshot.tick >= 20 ? 'Prepared for Casualties' : 'Nominal',
      severity: 'info',
      summary: 'Level 3 occupational trauma stabilization bay & AED station',
      details: [
        { label: 'AED Unit', value: 'Online / Ready' },
        { label: 'Oxygen Supply', value: '100%' }
      ]
    },
    {
      id: 'valve-coolant-108',
      kind: 'Valve',
      name: 'Main Isolation Valve MV-108',
      code: 'VLV-108',
      floorId: 1,
      x: 38,
      z: 24,
      status: snapshot.tick >= 9 ? 'Closed (Isolated)' : 'Open (Flowing)',
      severity: snapshot.tick >= 9 ? 'caution' : 'nominal',
      summary: 'High-pressure facility coolant & process water shutoff valve',
      details: [
        { label: 'Line Pressure', value: snapshot.tick >= 9 ? '1.2 bar' : '6.4 bar' },
        { label: 'Actuator', value: 'QNX Fail-Safe Electric' }
      ]
    },
    {
      id: 'valve-riser-201',
      kind: 'Valve',
      name: 'Standpipe Control Valve SV-201',
      code: 'VLV-201',
      floorId: 2,
      x: 22,
      z: 36,
      status: buildingFire.sprinklersActive ? 'Open Feeding Zone 201' : 'Standby',
      severity: buildingFire.sprinklersActive ? 'info' : 'nominal',
      summary: 'Floor 2 fire main isolation & pressure regulating valve',
      details: [
        { label: 'Static Pressure', value: '8.2 bar' },
        { label: 'Supervisory Switch', value: 'Monitored' }
      ]
    },
    {
      id: 'hvac-ahu-2',
      kind: 'HVAC',
      name: 'Air Handling Unit AHU-L2',
      code: 'HVAC-L2',
      floorId: 2,
      x: 58,
      z: 18,
      status: snapshot.tick >= 9 ? 'Dampers Locked / Smoke Exhaust' : 'Normal Supply',
      severity: snapshot.tick >= 9 ? 'caution' : 'nominal',
      summary: 'Level 2 conditioned supply & fire smoke exhaust plenum',
      details: [
        { label: 'Exhaust Rate', value: `${buildingFire.extractionCfm} CFM` },
        { label: 'Fire Dampers', value: snapshot.tick >= 9 ? 'Locked' : 'Open' }
      ]
    },
    {
      id: 'hvac-penthouse-m',
      kind: 'HVAC',
      name: 'Rooftop Exhaust & Chiller Plant',
      code: 'HVAC-M',
      floorId: 3,
      x: 56,
      z: 22,
      status: buildingFire.smokeExtractionActive ? 'Max Purge Extraction' : 'Normal Cooling',
      severity: buildingFire.smokeExtractionActive ? 'info' : 'nominal',
      summary: 'Primary mechanical ventilation & centrifugal chiller plant',
      details: [
        { label: 'Airflow', value: `${buildingFire.extractionCfm || 64200} CFM` },
        { label: 'Chiller Loop', value: 'Nominal' }
      ]
    },
    {
      id: 'ext-f1-a',
      kind: 'Extinguisher',
      name: 'Class ABC / CO2 Cabinet E-104',
      code: 'EXT-104',
      floorId: 1,
      x: 42,
      z: 38,
      status: 'Charged (Pin Intact)',
      severity: 'nominal',
      summary: 'Corridor mounted 9kg ABC + CO2 dual extinguisher cabinet',
      details: [{ label: 'Inspection', value: 'Current • 100% Pressure' }]
    },
    {
      id: 'ext-f2-a',
      kind: 'Extinguisher',
      name: 'Clean-Agent Cabinet E-204',
      code: 'EXT-204',
      floorId: 2,
      x: 38,
      z: 34,
      status: 'Charged (Ready)',
      severity: 'nominal',
      summary: 'Halotron clean-agent portable cabinet outside Lab 201 / Server 202',
      details: [{ label: 'Agent', value: 'Clean-Agent Electronics Safe' }]
    },
    {
      id: 'hydrant-f1-w',
      kind: 'Hydrant',
      name: 'West Yard Hydrant HYD-01',
      code: 'HYD-01',
      floorId: 1,
      x: 8,
      z: 54,
      status: 'Pressurized (1,500 GPM)',
      severity: 'nominal',
      summary: 'Exterior municipal high-flow twin 2.5" + 4.5" Storz hydrant',
      details: [{ label: 'Main Flow', value: '1,500 GPM @ 6.8 bar' }]
    },
    {
      id: 'hydrant-f2-standpipe',
      kind: 'Hydrant',
      name: 'Stair-B Standpipe Connection',
      code: 'STN-2B',
      floorId: 2,
      x: 68,
      z: 38,
      status: 'Pressurized 2.5" Outlet',
      severity: 'info',
      summary: 'Interior Class-I 2.5-inch hoseline connection in Stairwell B',
      details: [{ label: 'Pressure', value: '7.5 bar Static' }]
    },
    {
      id: 'radio-tower-main',
      kind: 'RadioTower',
      name: 'QNX Mesh Repeater RT-01',
      code: 'RAD-01',
      floorId: 3,
      x: 78,
      z: 14,
      status: 'Online (-58 dBm)',
      severity: 'nominal',
      summary: 'Dual-band UHF/700MHz human responder repeater',
      details: [
        { label: 'Signal', value: '-58 dBm Nominal' },
        { label: 'Backup UPS', value: '98% Charged' }
      ]
    }
  ];

  allEntities.push(...staticFacilityAssets);

  // Per-floor summaries descending so higher levels sit atop lower levels
  const floorSummaries: FloorNavigatorSummary[] = [...snapshot.building.floors]
    .sort((a, b) => b.orderIndex - a.orderIndex)
    .map((fl) => {
      const floorEnts = allEntities.filter((e) => e.floorId === fl.id);
      const zones = snapshot.building.zones.filter((z) => z.floorId === fl.id);
      const peakHazard = zones.reduce((m, z) => Math.max(m, z.hazardScore), 0);
      const hasIncident =
        snapshot.fires.some((f) => f.floorId === fl.id) ||
        snapshot.smoke.some((s) => s.floorId === fl.id) ||
        snapshot.gasClouds.some((g) => g.floorId === fl.id) ||
        peakHazard >= 0.45;
      const isRestricted =
        zones.some((z) => z.isolated) ||
        (fl.id === 2 && (buildingFire.fireDoorsClosed || snapshot.tick >= 9));
      const floorOccupants = snapshot.occupants.filter((o) => o.floorId === fl.id);
      const isEvacuated =
        snapshot.tick >= 18 &&
        (floorOccupants.length === 0 ||
          floorOccupants.every((o) => o.bucket === 'AlreadySafe' || o.bucket === 'AlreadyRescued'));
      return {
        floorId: fl.id,
        label: fl.label,
        kind: fl.kind,
        elevationM: fl.elevationM,
        hasIncident,
        hasSelectedTeam: selectedFf?.floorId === fl.id,
        hasSelectedRoom: selectedRoomObj?.floorId === fl.id,
        isRestricted,
        isEvacuated,
        cameraCount: floorEnts.filter((e) => e.kind === 'Camera').length,
        evacCount: snapshot.building.exits.filter((ex) => ex.floorId === fl.id && !ex.blocked)
          .length,
        firefighterCount: allEntities.filter(
          (e) =>
            e.floorId === fl.id &&
            (e.kind === 'Firefighter' ||
              e.kind === 'HazMat' ||
              e.kind === 'EMS' ||
              e.kind === 'Police' ||
              e.kind === 'Security')
        ).length,
        roomCount: snapshot.building.rooms.filter((r) => r.floorId === fl.id).length,
        peakHazard
      };
    });

  const entitiesOnFloor = allEntities.filter((e) => e.floorId === activeFloor.id);

  return {
    activeFloor,
    floorSummaries,
    entitiesOnFloor,
    allEntities
  };
}
