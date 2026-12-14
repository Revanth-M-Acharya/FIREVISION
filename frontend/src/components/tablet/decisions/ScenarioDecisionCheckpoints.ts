import type { ScenarioDefinition } from '../../../director/ScenarioCatalog';
import { formatDurationSeconds } from '../../../utils/formatters';
import type { DecisionCheckpoint } from './decisionTypes';

/**
 * Generates deterministic, scenario-aware Decision Checkpoints aligned with StoryClock
 * across Chapters 2, 3, 4, 5/6, and 8/9 for every scenario in SCENARIO_CATALOG.
 */
export function buildScenarioDecisionCheckpoints(
  scenario: ScenarioDefinition
): readonly DecisionCheckpoint[] {
  // Cumulative start time per chapter from StoryClock durations
  const chStart: number[] = [];
  let acc = 0;
  for (const ch of scenario.chapters) {
    chStart.push(acc);
    acc += Math.max(1, ch.estimatedDurationS);
  }

  const isHazmat = scenario.id === 'chemical-leak' || scenario.id === 'gas-leak';
  const isElectrical = scenario.id === 'electrical-fire' || scenario.id === 'server-room-fire';
  const isFlood = scenario.id === 'flood';
  const isMedical = scenario.id === 'medical-emergency';

  const t1 = (chStart[1] ?? 12) + 2; // Ch 2: Anomaly
  const t2 = (chStart[2] ?? 25) + 2; // Ch 3: Hazard Confirmed
  const t3 = (chStart[3] ?? 38) + 2; // Ch 4: Containment / Isolation
  const t4 = (chStart[5] ?? 66) + 2; // Ch 6: Rescue / Response Entry
  const t5 = (chStart[8] ?? 108) + 2; // Ch 9: Stabilization & Recovery Prep

  return [
    {
      id: `${scenario.id}-dec-1`,
      order: 1,
      title: 'Initial Anomaly Verification',
      chapterNumber: 2,
      triggerElapsedS: t1,
      windowDurationS: 18,
      incident: scenario.title,
      situationSummary: isMedical
        ? `Biometric collapse alert received from ${scenario.originZone}.`
        : `Abnormal telemetry escalation inside ${scenario.originZone}.`,
      affectedFloors: [2],
      priority: 'HIGH',
      recommendedTimeLabel: formatDurationSeconds(t1 + 4),
      currentRisks: ['Escalating anomaly trend', 'Personnel proximity inside zone'],
      qnxRecommendation: {
        suggestedAction: isHazmat
          ? `Deploy HAZMAT TEAM to sample ${scenario.originZone}`
          : isMedical
            ? `Dispatch EMS TEAM immediately to ${scenario.originZone}`
            : `Dispatch BRAVO TEAM recon sweep and close AHU dampers`,
        confidencePct: 94,
        reason: 'Early verification reduces unconfirmed exposure time by 14s.',
        etaLabel: '00:24',
        recommendedTeam: isHazmat ? 'HAZMAT TEAM' : isMedical ? 'EMS TEAM' : 'BRAVO TEAM'
      },
      options: [
        {
          id: `${scenario.id}-dec-1-a`,
          label: isHazmat
            ? 'Dispatch HazMat Sampling'
            : isMedical
              ? 'Dispatch EMS Primary'
              : 'Dispatch Bravo Check',
          command: 'Dispatch Team',
          team: isHazmat ? 'HAZMAT TEAM' : isMedical ? 'EMS TEAM' : 'BRAVO TEAM',
          targetLabel: scenario.originZone,
          floorId: 2,
          requiredResource: isMedical ? 'Medical' : 'SCBA',
          followsQnx: true,
          feedbackText: `Command Accepted: Primary verification unit en route to ${scenario.originZone}.`,
          resultText: 'Early hazard verification confirmed without delay.'
        },
        {
          id: `${scenario.id}-dec-1-b`,
          label: 'Hold & Request Additional Scan',
          command: 'Hold Position',
          team: 'SECURITY',
          targetLabel: scenario.originZone,
          floorId: 2,
          requiredResource: 'Access',
          followsQnx: false,
          feedbackText: 'Warning: Holding teams while anomaly intensifies in origin sector.',
          resultText: 'Verification delayed pending secondary confirmation.'
        },
        {
          id: `${scenario.id}-dec-1-c`,
          label: 'Pre-Alert Medical Bay',
          command: 'Request EMS',
          team: 'EMS TEAM',
          targetLabel: 'Medical Bay 301',
          floorId: 3,
          requiredResource: 'Medical',
          followsQnx: false,
          feedbackText: 'EMS Team placed on forward readiness posture.',
          resultText: 'Medical bay primed ahead of primary entry.'
        }
      ]
    },
    {
      id: `${scenario.id}-dec-2`,
      order: 2,
      title: 'Confirmed Incident & Isolation',
      chapterNumber: 3,
      triggerElapsedS: t2,
      windowDurationS: 18,
      incident: scenario.title,
      situationSummary: `Multi-sensor validation reaches 99% confidence for ${scenario.originZone}.`,
      affectedFloors: [2, 1],
      priority: 'CRITICAL',
      recommendedTimeLabel: formatDurationSeconds(t2 + 5),
      currentRisks: [
        isFlood ? 'Water surge approaching switchgear' : 'Plume / smoke spreading to Corridor B',
        'Adjacent Server Facility 202 exposure'
      ],
      qnxRecommendation: {
        suggestedAction:
          isElectrical || isFlood
            ? `Isolate Power on Floor 2 & Lock ${scenario.originZone}`
            : `Seal Fire Door FD-12 and Shutdown HVAC`,
        confidencePct: 97,
        reason: 'Prevents hazard migration into central corridors and critical servers.',
        etaLabel: '00:18',
        recommendedTeam: 'CHARLIE TEAM'
      },
      options: [
        {
          id: `${scenario.id}-dec-2-a`,
          label: isElectrical || isFlood ? 'Isolate Power & Lock Zone' : 'Seal Fire Door FD-12',
          command: isElectrical || isFlood ? 'Isolate Power' : 'Seal Fire Door',
          team: 'CHARLIE TEAM',
          targetLabel: scenario.originZone,
          floorId: 2,
          requiredResource: 'Access',
          followsQnx: true,
          feedbackText: `Command Accepted: ${isElectrical || isFlood ? 'Sector power isolated' : 'Fire Door FD-12 sealed'} cleanly.`,
          resultText: 'Adjacent rooms and corridors shielded from spread.'
        },
        {
          id: `${scenario.id}-dec-2-b`,
          label: 'Shutdown HVAC System',
          command: 'Shutdown HVAC',
          team: 'SECURITY',
          targetLabel: 'AHU-L2 Plenum',
          floorId: 2,
          requiredResource: 'Power',
          followsQnx: true,
          feedbackText: 'Command Accepted: Facility air handling dampers locked shut.',
          resultText: 'Cross-zone airborne migration halted.'
        },
        {
          id: `${scenario.id}-dec-2-c`,
          label: 'Prioritize Containment First',
          command: 'Prioritize Containment',
          team: 'ALPHA TEAM',
          targetLabel: scenario.originZone,
          floorId: 2,
          requiredResource: isHazmat ? 'SCBA' : 'Water',
          followsQnx: false,
          feedbackText: 'Alpha Team tasked to immediate perimeter containment.',
          resultText: 'Attack team holding line outside origin doorway.'
        }
      ]
    },
    {
      id: `${scenario.id}-dec-3`,
      order: 3,
      title: 'Evacuation & Suppression Posture',
      chapterNumber: 4,
      triggerElapsedS: t3,
      windowDurationS: 20,
      incident: scenario.title,
      situationSummary: `Corridor B compromised. Evacuation flow & active mitigation require coordination.`,
      affectedFloors: [2, 1],
      priority: 'IMMEDIATE',
      recommendedTimeLabel: formatDurationSeconds(t3 + 5),
      currentRisks: ['Corridor bottleneck risk', 'Rising thermal/toxic concentration'],
      qnxRecommendation: {
        suggestedAction:
          isHazmat || isFlood || isMedical
            ? 'Evacuate Floor 2 via Stair-A & Activate Positive Pressure'
            : 'Enable Sprinklers & Dispatch Alpha Team via Stair-B',
        confidencePct: 96,
        reason: 'Separates evacuating civilians cleanly from incoming attack crews.',
        etaLabel: '00:42',
        recommendedTeam: 'ALPHA TEAM'
      },
      options: [
        {
          id: `${scenario.id}-dec-3-a`,
          label: isHazmat || isFlood ? 'Evacuate Floor 2 (Stair-A)' : 'Enable Sprinklers & Attack',
          command: isHazmat || isFlood ? 'Evacuate Floor' : 'Enable Sprinklers',
          team: isHazmat || isFlood ? 'SECURITY' : 'ALPHA TEAM',
          targetLabel: 'Level 2 Wing',
          floorId: 2,
          requiredResource: isHazmat || isFlood ? 'Access' : 'Water',
          followsQnx: true,
          feedbackText: `Command Accepted: ${isHazmat || isFlood ? 'Security directing dynamic Stair-A egress' : 'Zone sprinklers activated with Alpha Team advance'}.`,
          resultText: 'Evacuation corridor secured and suppression underway.'
        },
        {
          id: `${scenario.id}-dec-3-b`,
          label: 'Activate Positive Pressure',
          command: 'Activate Positive Pressure',
          team: 'CHARLIE TEAM',
          targetLabel: 'Stairwell B Airlock',
          floorId: 2,
          requiredResource: 'Power',
          followsQnx: true,
          feedbackText: 'Command Accepted: Stairwell B pressurized at +35 Pa.',
          resultText: 'Smoke-free responder staging corridor established.'
        },
        {
          id: `${scenario.id}-dec-3-c`,
          label: 'Request Police Cordon',
          command: 'Request Police',
          team: 'POLICE',
          targetLabel: 'South-West Gate',
          floorId: 1,
          requiredResource: 'Access',
          followsQnx: false,
          feedbackText: 'Police Perimeter Unit locking external gate lanes.',
          resultText: 'External apparatus staging unobstructed.'
        }
      ]
    },
    {
      id: `${scenario.id}-dec-4`,
      order: 4,
      title: 'Rescue & Tactical Intervention',
      chapterNumber: 6,
      triggerElapsedS: t4,
      windowDurationS: 20,
      incident: scenario.title,
      situationSummary: `Victim signal localized inside ${scenario.originZone}. External crews staged on South Apron.`,
      affectedFloors: [2, 1],
      priority: 'IMMEDIATE',
      recommendedTimeLabel: formatDurationSeconds(t4 + 5),
      currentRisks: ['SCBA air reserve depletion', 'Victim survivability decline'],
      qnxRecommendation: {
        suggestedAction: 'Prioritize Rescue via Bravo Team & Stage EMS Team at Stair-B',
        confidencePct: 98,
        reason: 'Direct Stair-B path avoids high-density smoke pocket.',
        etaLabel: '00:55',
        recommendedTeam: 'BRAVO TEAM'
      },
      options: [
        {
          id: `${scenario.id}-dec-4-a`,
          label: 'Prioritize Rescue (Bravo Team)',
          command: 'Prioritize Rescue',
          team: 'BRAVO TEAM',
          targetLabel: scenario.originZone,
          floorId: 2,
          requiredResource: 'SCBA',
          followsQnx: true,
          feedbackText: 'Command Accepted: Bravo Team executing priority extraction via Stair-B.',
          resultText: 'Trapped technician reached ahead of critical window.'
        },
        {
          id: `${scenario.id}-dec-4-b`,
          label: 'Request HazMat Decontamination',
          command: 'Request HazMat',
          team: 'HAZMAT TEAM',
          targetLabel: 'South Triage Bay',
          floorId: 1,
          requiredResource: 'Foam',
          followsQnx: false,
          feedbackText: 'HazMat Team establishing wet decontamination lane.',
          resultText: 'Secondary contamination risk eliminated.'
        },
        {
          id: `${scenario.id}-dec-4-c`,
          label: 'Dispatch EMS Forward',
          command: 'Request EMS',
          team: 'EMS TEAM',
          targetLabel: 'Floor 1 Stair-B Base',
          floorId: 1,
          requiredResource: 'Medical',
          followsQnx: false,
          feedbackText: 'EMS Paramedics moving stretcher to Stair-B base airlock.',
          resultText: 'Zero-delay ALS handoff positioned.'
        }
      ]
    },
    {
      id: `${scenario.id}-dec-5`,
      order: 5,
      title: 'Incident Stabilization & Recovery',
      chapterNumber: 9,
      triggerElapsedS: t5,
      windowDurationS: 22,
      incident: scenario.title,
      situationSummary: `Primary threat abated in ${scenario.originZone}. Purge ventilation and recovery verification ready.`,
      affectedFloors: [2, 3],
      priority: 'HIGH',
      recommendedTimeLabel: formatDurationSeconds(t5 + 6),
      currentRisks: ['Residual smoke / pocket gas', 'Unverified electrical restart load'],
      qnxRecommendation: {
        suggestedAction: 'Open Ventilation Purge & Declare Safe Zone after sweep',
        confidencePct: 95,
        reason: 'Clears residual atmosphere before restoring 480V production power.',
        etaLabel: '01:18',
        recommendedTeam: 'CHARLIE TEAM'
      },
      options: [
        {
          id: `${scenario.id}-dec-5-a`,
          label: 'Open Ventilation Purge',
          command: 'Open Ventilation',
          team: 'CHARLIE TEAM',
          targetLabel: 'Rooftop Exhaust Plant',
          floorId: 3,
          requiredResource: 'Power',
          followsQnx: true,
          feedbackText: 'Command Accepted: High-volume roof exhaust clearing residual atmosphere.',
          resultText: 'Clean air baselines restored inside origin bay.'
        },
        {
          id: `${scenario.id}-dec-5-b`,
          label: 'Declare Safe Zone (Muster A)',
          command: 'Declare Safe Zone',
          team: 'SECURITY',
          targetLabel: 'Muster Zone A & Level 2',
          floorId: 2,
          requiredResource: 'Access',
          followsQnx: true,
          feedbackText: 'Command Accepted: Zone verified zero hotspots and cleared.',
          resultText: 'Personnel accountability and safety sweep complete.'
        },
        {
          id: `${scenario.id}-dec-5-c`,
          label: 'Restore Facility Power',
          command: 'Restore Power',
          team: 'ALPHA TEAM',
          targetLabel: '480V Main Switchgear',
          floorId: 1,
          requiredResource: 'Power',
          followsQnx: false,
          feedbackText: 'Warning: Staged power restoration queued after isolation checks.',
          resultText: 'Switchgear energized cleanly under supervision.'
        }
      ]
    }
  ];
}
