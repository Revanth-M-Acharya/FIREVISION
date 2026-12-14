import type { ScenarioDefinition } from '../../../director/ScenarioCatalog';
import type { DecisionCheckpoint, DecisionChoiceOption } from '../decisions/decisionTypes';

export type GuidedLoopStage =
  | 'BRIEFING'
  | 'RUNNING'
  | 'CHECKPOINT_PAUSE'
  | 'COMMAND_ACCEPTED'
  | 'MISSION_COMPLETE';

export interface EvidenceRevealItem {
  readonly id: string;
  readonly sensorType: string;
  readonly label: string;
  readonly value: string;
  readonly status: 'CRITICAL' | 'HIGH' | 'WARNING' | 'INFO';
}

export interface TacticalChoiceCardModel {
  readonly option: DecisionChoiceOption;
  readonly letter: 'A' | 'B' | 'C' | 'D' | 'E';
  readonly stars: 1 | 2 | 3 | 4 | 5;
  readonly isRecommended: boolean;
  readonly advantages: string;
  readonly risks: string;
  readonly expectedOutcome: string;
  readonly resourceUsage: string;
  readonly estimatedTimeS: number;
  readonly affectedObjectives: string;
}

export interface GuidedCheckpointPackage {
  readonly checkpoint: DecisionCheckpoint;
  readonly headline: string;
  readonly incidentType: string;
  readonly severityLabel: string;
  readonly timeLabel: string;
  readonly floorId: number;
  readonly floorLabel: string;
  readonly affectedZone: string;
  readonly missionPhaseLabel: string;
  readonly escalationEtaS: number;
  readonly evidenceChain: readonly EvidenceRevealItem[];
  readonly radioSpeaker: string;
  readonly radioChannel: string;
  readonly radioTranscript: string;
  readonly qnxAssessment: {
    readonly situation: string;
    readonly evidenceSummary: readonly string[];
    readonly prediction: string;
    readonly confidencePct: number;
    readonly reasoning: readonly string[];
    readonly ifIgnored: string;
  };
  readonly choices: readonly TacticalChoiceCardModel[];
}

export interface MissionBriefingModel {
  readonly missionName: string;
  readonly commanderName: string;
  readonly buildingName: string;
  readonly weatherLabel: string;
  readonly objectivesPreview: readonly string[];
  readonly knownHazards: readonly string[];
  readonly initialDeployment: readonly { team: string; role: string; sector: string }[];
  readonly availableResources: readonly string[];
  readonly scenario: ScenarioDefinition;
}
