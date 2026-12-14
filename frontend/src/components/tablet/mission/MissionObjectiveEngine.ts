import type { ScenarioDefinition } from '../../../director/ScenarioCatalog';
import type { DigitalTwinSnapshot } from '../../../types/snapshot';
import type { FacilitySystemStates, IssuedCommandRecord } from '../decisions/decisionTypes';
import type { MissionObjectiveDefinition, ObjectivePriority } from './missionTypes';

export function priorityWeight(priority: ObjectivePriority): number {
  switch (priority) {
    case 'MISSION CRITICAL':
      return 6;
    case 'LIFE SAFETY':
      return 5;
    case 'CRITICAL':
      return 4;
    case 'HIGH':
      return 3;
    case 'NORMAL':
      return 2;
    case 'LOW':
    default:
      return 1;
  }
}

export function buildScenarioObjectivesCatalog(
  scenario: ScenarioDefinition
): readonly MissionObjectiveDefinition[] {
  const origin = scenario.originZone;
  const isChemical = scenario.id === 'chemical-leak' || scenario.id === 'gas-leak';
  const isElectrical = scenario.id === 'electrical-fire';
  const isFlood = scenario.id === 'flood';
  const isMedical = scenario.id === 'medical-emergency';

  const coreObjectives: MissionObjectiveDefinition[] = [
    {
      id: 'obj-m1-confirm',
      order: 1,
      title: 'Confirm Incident & Sensor Verification',
      description: `Verify multi-sensor telemetry inside ${origin} and establish command perimeter.`,
      category: 'Primary',
      priority: 'HIGH',
      requiredTeams: ['SECURITY', 'ALPHA TEAM'],
      location: origin,
      estimatedTimeS: 14,
      unlockChapter: 1,
      completeChapter: 3,
      deadlineElapsedS: 45,
      dependencies: [],
      rewardPoints: 100,
      penaltyPoints: 60,
      matchingCommands: ['Lock Zone', 'Dispatch Team']
    },
    {
      id: 'obj-m2-dispatch-alpha',
      order: 2,
      title: 'Dispatch Alpha Team to Forward Staging',
      description: `Deploy Alpha Team with SCBA and thermal imaging into ${origin} approach corridor.`,
      category: 'Primary',
      priority: 'CRITICAL',
      requiredTeams: ['ALPHA TEAM'],
      location: 'Stair-B Corridor',
      estimatedTimeS: 18,
      unlockChapter: 2,
      completeChapter: 4,
      deadlineElapsedS: 65,
      dependencies: ['obj-m1-confirm'],
      rewardPoints: 120,
      penaltyPoints: 80,
      matchingCommands: ['Dispatch Team', 'Prioritize Containment']
    },
    {
      id: 'obj-m3-electrical',
      order: 3,
      title: isFlood ? 'Isolate Flooded Electrical Distribution' : 'Secure Electrical Isolation',
      description: `De-energize localized busbars and seal fire dampers around ${origin} prior to suppression.`,
      category: 'Critical',
      priority: 'MISSION CRITICAL',
      requiredTeams: ['SECURITY', 'ALPHA TEAM'],
      location: isElectrical ? 'Electrical Room 111' : 'Substation Breaker Panel',
      estimatedTimeS: 16,
      unlockChapter: 3,
      completeChapter: 5,
      deadlineElapsedS: 80,
      dependencies: ['obj-m1-confirm'],
      rewardPoints: 150,
      penaltyPoints: 120,
      matchingCommands: ['Isolate Power', 'Seal Fire Door', 'Shutdown HVAC']
    },
    {
      id: 'obj-m4-evacuate',
      order: 4,
      title: 'Evacuate East Wing & Perimeter Control',
      description: 'Guide civilians out pressurized Exit A/B while Police secure access roads.',
      category: 'Primary',
      priority: 'LIFE SAFETY',
      requiredTeams: ['POLICE', 'SECURITY'],
      location: 'East Wing / Gate A',
      estimatedTimeS: 24,
      unlockChapter: 4,
      completeChapter: 6,
      deadlineElapsedS: 105,
      dependencies: ['obj-m2-dispatch-alpha'],
      rewardPoints: 180,
      penaltyPoints: 140,
      matchingCommands: ['Evacuate Floor', 'Declare Safe Zone', 'Request Police']
    },
    {
      id: 'obj-m5-protect-core',
      order: 5,
      title: isChemical ? 'Contain Chemical & Gas Plume' : 'Protect Critical Storage & Fire Doors',
      description: `Maintain airtight compartment boundaries to halt spread beyond ${origin}.`,
      category: 'Secondary',
      priority: 'CRITICAL',
      requiredTeams: ['HAZMAT TEAM', 'BRAVO TEAM'],
      location: origin,
      estimatedTimeS: 22,
      unlockChapter: 4,
      completeChapter: 7,
      deadlineElapsedS: 125,
      dependencies: ['obj-m3-electrical'],
      rewardPoints: 140,
      penaltyPoints: 100,
      matchingCommands: ['Seal Fire Door', 'Close Dampers', 'Request HazMat']
    },
    {
      id: 'obj-m6-rescue',
      order: 6,
      title: 'Locate & Rescue Trapped Technician',
      description: `Execute interior search on Floor 2/3, stabilize patient with EMS, and extract via Stair-B.`,
      category: 'Emergency',
      priority: 'LIFE SAFETY',
      requiredTeams: ['BRAVO TEAM', 'EMS TEAM'],
      location: origin,
      estimatedTimeS: 28,
      unlockChapter: 5,
      completeChapter: 8,
      deadlineElapsedS: 155,
      dependencies: ['obj-m2-dispatch-alpha', 'obj-m4-evacuate'],
      rewardPoints: 240,
      penaltyPoints: 200,
      matchingCommands: ['Prioritize Rescue', 'Request EMS', 'Split Team']
    },
    {
      id: 'obj-m7-suppress',
      order: 7,
      title: isChemical
        ? 'Neutralize Hazardous Release Source'
        : isFlood
          ? 'Contain Water Main & Activate Drainage'
          : 'Suppress Fire Origin & Knockdown',
      description: `Engage primary attack and controlled suppression inside ${origin}.`,
      category: 'Primary',
      priority: 'MISSION CRITICAL',
      requiredTeams: ['ALPHA TEAM', 'CHARLIE TEAM'],
      location: origin,
      estimatedTimeS: 26,
      unlockChapter: 6,
      completeChapter: 8,
      deadlineElapsedS: 170,
      dependencies: ['obj-m3-electrical', 'obj-m5-protect-core'],
      rewardPoints: 220,
      penaltyPoints: 160,
      matchingCommands: ['Enable Sprinklers', 'Dispatch Team', 'Prioritize Containment']
    },
    {
      id: 'obj-m8-ventilate',
      order: 8,
      title: 'Ventilate Building & Positive Pressure',
      description:
        'Purge residual smoke and toxic fumes through controlled positive-pressure stairwell fans.',
      category: 'Secondary',
      priority: 'HIGH',
      requiredTeams: ['CHARLIE TEAM', 'HAZMAT TEAM'],
      location: 'HVAC Plant & Upper Risers',
      estimatedTimeS: 20,
      unlockChapter: 8,
      completeChapter: 9,
      deadlineElapsedS: null,
      dependencies: ['obj-m7-suppress'],
      rewardPoints: 130,
      penaltyPoints: 70,
      matchingCommands: ['Open Ventilation', 'Activate Positive Pressure']
    },
    {
      id: 'obj-m9-restore',
      order: 9,
      title: 'Restore Safe Facility Systems & Clearance',
      description:
        'Verify zero thermal re-ignition and air quality clearance before staged power restoration.',
      category: 'Primary',
      priority: 'NORMAL',
      requiredTeams: ['SECURITY', 'HAZMAT TEAM'],
      location: 'Facility Main Control',
      estimatedTimeS: 18,
      unlockChapter: 9,
      completeChapter: 10,
      deadlineElapsedS: null,
      dependencies: ['obj-m6-rescue', 'obj-m8-ventilate'],
      rewardPoints: 140,
      penaltyPoints: 90,
      matchingCommands: ['Restore Power', 'Unlock Zone', 'Declare Safe Zone']
    },
    {
      id: 'obj-m10-complete',
      order: 10,
      title: 'Confirm All-Clear & Mission Complete',
      description:
        'Account for all responders and occupants and hand site back to facility safety.',
      category: 'Primary',
      priority: 'HIGH',
      requiredTeams: ['ALPHA TEAM', 'EMS TEAM', 'POLICE'],
      location: 'Exterior Incident Command Post',
      estimatedTimeS: 12,
      unlockChapter: 10,
      completeChapter: 11,
      deadlineElapsedS: null,
      dependencies: ['obj-m9-restore'],
      rewardPoints: 200,
      penaltyPoints: 50,
      matchingCommands: ['Declare Safe Zone', 'Recall Team']
    },
    {
      id: 'obj-opt-equipment',
      order: 11,
      title: isChemical
        ? 'Recover Hazardous Material Samples'
        : 'Protect Adjacent Server & Lab Equipment',
      description:
        'Shield adjacent high-value telemetry racks and isolate sealed material canisters.',
      category: 'Optional',
      priority: 'NORMAL',
      requiredTeams: ['CHARLIE TEAM'],
      location: 'Server Facility 202',
      estimatedTimeS: 18,
      unlockChapter: 5,
      completeChapter: 9,
      deadlineElapsedS: null,
      dependencies: ['obj-m3-electrical'],
      rewardPoints: 120,
      penaltyPoints: 0,
      matchingCommands: ['Seal Fire Door', 'Lock Zone', 'Dispatch Team']
    },
    {
      id: 'obj-opt-env',
      order: 12,
      title: 'Prevent Environmental Runoff & Recover Data Drives',
      description: 'Engage drainage containment berms and secure local black-box audit storage.',
      category: 'Optional',
      priority: 'LOW',
      requiredTeams: ['HAZMAT TEAM', 'SECURITY'],
      location: isMedical ? 'Medical Bay 301' : 'Drainage Sump & Vault',
      estimatedTimeS: 20,
      unlockChapter: 7,
      completeChapter: 10,
      deadlineElapsedS: null,
      dependencies: ['obj-m5-protect-core'],
      rewardPoints: 110,
      penaltyPoints: 0,
      matchingCommands: ['Close Dampers', 'Disable Sprinklers']
    },
    {
      id: 'obj-hid-flashover',
      order: 13,
      title: isFlood
        ? 'Emergency Secondary Valve Bypass'
        : isChemical
          ? 'Emergency Neutralization Buffer Lock'
          : 'Emergency Secondary Flashover Watch',
      description: `Hidden escalation triggered during peak hazard phase in ${origin}.`,
      category: 'Hidden',
      priority: 'CRITICAL',
      requiredTeams: ['ALPHA TEAM', 'HAZMAT TEAM'],
      location: origin,
      estimatedTimeS: 15,
      unlockChapter: 6,
      completeChapter: 9,
      deadlineElapsedS: 165,
      dependencies: ['obj-m5-protect-core'],
      rewardPoints: 175,
      penaltyPoints: 110,
      matchingCommands: ['Shutdown HVAC', 'Prioritize Containment', 'Enable Sprinklers'],
      hiddenUntilElapsedS: 48
    }
  ];

  return coreObjectives;
}

export function detectMissionFailures(
  scenario: ScenarioDefinition,
  snapshot: DigitalTwinSnapshot,
  facilitySystems: FacilitySystemStates,
  issuedCommands: readonly IssuedCommandRecord[],
  missionElapsedS: number
): readonly string[] {
  const failures: string[] = [];
  const activeFires = snapshot.fires.length;
  const maxGas = snapshot.gasClouds.reduce((m, g) => Math.max(m, g.coPpm), 0);

  // Power restored before active fire/hazard cleared
  const powerRestoredCmd = issuedCommands.find((c) => c.command === 'Restore Power');
  if (powerRestoredCmd && (activeFires > 0 || maxGas > 80) && scenario.id !== 'medical-emergency') {
    failures.push('FAILURE: Electrical power restored while active thermal/gas hazard persisted.');
  }

  // Late incident with unsealed fire doors
  if (missionElapsedS > 75 && !facilitySystems.fireDoorsSealed && issuedCommands.length > 0) {
    failures.push('WARNING: Perimeter fire doors remained unsealed during peak spread phase.');
  }

  // Ventilation opened prematurely during active smoke/gas suppression phase
  const ventOpened = issuedCommands.find((c) => c.command === 'Open Ventilation');
  if (ventOpened && ventOpened.issuedAtS < 50 && activeFires > 0) {
    failures.push('FAILURE: Ventilation opened prior to knockdown — oxygen fed combustion plume.');
  }

  return failures;
}
