import type { TeamUnitId } from '../tabletTeamModels';

export type CommandActionType =
  | 'Dispatch Team'
  | 'Recall Team'
  | 'Split Team'
  | 'Hold Position'
  | 'Evacuate Floor'
  | 'Seal Fire Door'
  | 'Lock Zone'
  | 'Unlock Zone'
  | 'Close Dampers'
  | 'Open Ventilation'
  | 'Activate Positive Pressure'
  | 'Shutdown HVAC'
  | 'Enable Sprinklers'
  | 'Disable Sprinklers'
  | 'Isolate Power'
  | 'Restore Power'
  | 'Request EMS'
  | 'Request Police'
  | 'Request HazMat'
  | 'Prioritize Rescue'
  | 'Prioritize Containment'
  | 'Declare Safe Zone';

export type TeamExecutionStage =
  | 'READY'
  | 'MOVING'
  | 'ARRIVED'
  | 'SEARCHING'
  | 'CONTAINING'
  | 'SUPPRESSING'
  | 'RESCUING'
  | 'RETURNING'
  | 'STANDBY';

export type CommandConfirmationStage =
  | 'Command Issued'
  | 'Team Assigned'
  | 'Acknowledged'
  | 'En Route'
  | 'Executing'
  | 'Completed'
  | 'Reported';

export type ResourceRequirementKind = 'SCBA' | 'Medical' | 'Foam' | 'Water' | 'Power' | 'Access';

export interface DecisionChoiceOption {
  readonly id: string;
  readonly label: string;
  readonly command: CommandActionType;
  readonly team: TeamUnitId;
  readonly targetLabel: string;
  readonly floorId: number;
  readonly requiredResource: ResourceRequirementKind;
  readonly followsQnx: boolean;
  readonly feedbackText: string;
  readonly resultText: string;
}

export interface DecisionCheckpoint {
  readonly id: string;
  readonly order: number;
  readonly title: string;
  readonly chapterNumber: number;
  readonly triggerElapsedS: number;
  readonly windowDurationS: number;
  readonly incident: string;
  readonly situationSummary: string;
  readonly affectedFloors: readonly number[];
  readonly priority: 'MEDIUM' | 'HIGH' | 'CRITICAL' | 'IMMEDIATE';
  readonly recommendedTimeLabel: string;
  readonly currentRisks: readonly string[];
  readonly qnxRecommendation: {
    readonly suggestedAction: string;
    readonly confidencePct: number;
    readonly reason: string;
    readonly etaLabel: string;
    readonly recommendedTeam: TeamUnitId;
  };
  readonly options: readonly DecisionChoiceOption[];
}

export interface IssuedCommandRecord {
  readonly id: string;
  readonly issuedAtS: number;
  readonly issuedTimeLabel: string;
  readonly commander: string;
  readonly command: CommandActionType;
  readonly team: TeamUnitId;
  readonly targetLabel: string;
  readonly floorId: number;
  readonly checkpointId?: string;
  readonly cooldownUntilS: number;
  readonly executionDurationS: number;
  readonly status: 'Accepted' | 'Warning' | 'Completed';
  readonly qnxFeedback: string;
  readonly resultSummary: string;
}

export interface FacilitySystemStates {
  readonly fireDoorsSealed: boolean;
  readonly lockedZones: readonly string[];
  readonly dampersClosed: boolean;
  readonly ventilationOpen: boolean;
  readonly positivePressureActive: boolean;
  readonly hvacShutdown: boolean;
  readonly sprinklersEnabled: boolean;
  readonly powerIsolated: boolean;
  readonly safeZonesDeclared: readonly string[];
}

export interface TeamAvailabilityInfo {
  readonly team: TeamUnitId;
  readonly available: boolean;
  readonly reason: string;
  readonly cooldownRemainingS: number;
  readonly executionStage: TeamExecutionStage;
  readonly activeCommand: IssuedCommandRecord | null;
  readonly confirmationStage: CommandConfirmationStage | null;
}

export interface EvaluatedDecisionState {
  readonly checkpoints: readonly DecisionCheckpoint[];
  readonly activeCheckpoint: DecisionCheckpoint | null;
  readonly remainingWindowS: number;
  readonly expiredCheckpointIds: readonly string[];
  readonly pendingCount: number;
  readonly teamAvailability: Readonly<Record<TeamUnitId, TeamAvailabilityInfo>>;
  readonly confirmationPipeline: readonly CommandConfirmationStage[];
  readonly latestConfirmationIndex: number;
  readonly latestFeedback: string;
}
