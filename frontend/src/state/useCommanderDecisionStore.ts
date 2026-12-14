import { create } from 'zustand';
import { formatDurationSeconds } from '../utils/formatters';
import { defaultCommandCooldownS } from '../components/tablet/decisions/CommanderDecisionEngine';
import type {
  CommandActionType,
  FacilitySystemStates,
  IssuedCommandRecord
} from '../components/tablet/decisions/decisionTypes';
import type { TeamUnitId } from '../components/tablet/tabletTeamModels';

const INITIAL_FACILITY_STATES: FacilitySystemStates = {
  fireDoorsSealed: false,
  lockedZones: [],
  dampersClosed: false,
  ventilationOpen: false,
  positivePressureActive: false,
  hvacShutdown: false,
  sprinklersEnabled: false,
  powerIsolated: false,
  safeZonesDeclared: []
};

function applyFacilityEffect(
  prev: FacilitySystemStates,
  command: CommandActionType,
  targetLabel: string
): FacilitySystemStates {
  switch (command) {
    case 'Seal Fire Door':
      return { ...prev, fireDoorsSealed: true };
    case 'Lock Zone':
      return {
        ...prev,
        lockedZones: prev.lockedZones.includes(targetLabel)
          ? prev.lockedZones
          : [...prev.lockedZones, targetLabel]
      };
    case 'Unlock Zone':
      return {
        ...prev,
        lockedZones: prev.lockedZones.filter((z) => z !== targetLabel)
      };
    case 'Close Dampers':
      return { ...prev, dampersClosed: true };
    case 'Open Ventilation':
      return { ...prev, ventilationOpen: true, dampersClosed: false };
    case 'Activate Positive Pressure':
      return { ...prev, positivePressureActive: true };
    case 'Shutdown HVAC':
      return { ...prev, hvacShutdown: true, dampersClosed: true };
    case 'Enable Sprinklers':
      return { ...prev, sprinklersEnabled: true };
    case 'Disable Sprinklers':
      return { ...prev, sprinklersEnabled: false };
    case 'Isolate Power':
      return { ...prev, powerIsolated: true };
    case 'Restore Power':
      return { ...prev, powerIsolated: false };
    case 'Declare Safe Zone':
      return {
        ...prev,
        safeZonesDeclared: prev.safeZonesDeclared.includes(targetLabel)
          ? prev.safeZonesDeclared
          : [...prev.safeZonesDeclared, targetLabel]
      };
    default:
      return prev;
  }
}

export interface IssueCommandInput {
  readonly missionElapsedS: number;
  readonly command: CommandActionType;
  readonly team: TeamUnitId;
  readonly targetLabel: string;
  readonly floorId: number;
  readonly checkpointId?: string;
  readonly optionId?: string;
  readonly feedbackText?: string;
  readonly resultText?: string;
  readonly warning?: boolean;
}

interface CommanderDecisionStoreState {
  readonly issuedCommands: readonly IssuedCommandRecord[];
  readonly decidedCheckpoints: Readonly<Record<string, string>>;
  readonly loggedExpiredCheckpoints: readonly string[];
  readonly facilitySystems: FacilitySystemStates;
  readonly selectedMapTeam: TeamUnitId;

  setSelectedMapTeam: (team: TeamUnitId) => void;
  issueCommand: (input: IssueCommandInput) => IssuedCommandRecord;
  markCheckpointExpired: (checkpointId: string) => void;
  resetCommanderDecisions: () => void;
}

export const useCommanderDecisionStore = create<CommanderDecisionStoreState>((set, get) => ({
  issuedCommands: [],
  decidedCheckpoints: {},
  loggedExpiredCheckpoints: [],
  facilitySystems: INITIAL_FACILITY_STATES,
  selectedMapTeam: 'ALPHA TEAM',

  setSelectedMapTeam: (selectedMapTeam) => set({ selectedMapTeam }),

  issueCommand: (input) => {
    const state = get();
    const { executionS, cooldownS } = defaultCommandCooldownS(input.command);
    const id = `cmd-${state.issuedCommands.length + 1}-${Math.round(input.missionElapsedS)}`;
    const record: IssuedCommandRecord = {
      id,
      issuedAtS: input.missionElapsedS,
      issuedTimeLabel: formatDurationSeconds(Math.round(input.missionElapsedS)),
      commander: 'Revanth Acharya',
      command: input.command,
      team: input.team,
      targetLabel: input.targetLabel,
      floorId: input.floorId,
      checkpointId: input.checkpointId,
      cooldownUntilS: input.missionElapsedS + cooldownS,
      executionDurationS: executionS,
      status: input.warning ? 'Warning' : 'Accepted',
      qnxFeedback:
        input.feedbackText ??
        `Command Accepted: ${input.command} assigned to ${input.team} at ${input.targetLabel} (ETA ${formatDurationSeconds(Math.round(input.missionElapsedS + executionS))}).`,
      resultSummary:
        input.resultText ??
        `${input.team} executing ${input.command} on Floor ${input.floorId} (${input.targetLabel}).`
    };

    const nextDecided =
      input.checkpointId && input.optionId
        ? { ...state.decidedCheckpoints, [input.checkpointId]: input.optionId }
        : state.decidedCheckpoints;

    set({
      issuedCommands: [...state.issuedCommands, record],
      decidedCheckpoints: nextDecided,
      facilitySystems: applyFacilityEffect(state.facilitySystems, input.command, input.targetLabel)
    });

    return record;
  },

  markCheckpointExpired: (checkpointId) =>
    set((s) => ({
      loggedExpiredCheckpoints: s.loggedExpiredCheckpoints.includes(checkpointId)
        ? s.loggedExpiredCheckpoints
        : [...s.loggedExpiredCheckpoints, checkpointId],
      decidedCheckpoints: { ...s.decidedCheckpoints, [checkpointId]: 'EXPIRED' }
    })),

  resetCommanderDecisions: () =>
    set({
      issuedCommands: [],
      decidedCheckpoints: {},
      loggedExpiredCheckpoints: [],
      facilitySystems: INITIAL_FACILITY_STATES,
      selectedMapTeam: 'ALPHA TEAM'
    })
}));
