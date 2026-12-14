import { create } from 'zustand';

export interface AcceptedCommandBanner {
  readonly command: string;
  readonly team: string;
  readonly radioReply: string;
}

interface GuidedGameplayState {
  readonly guidedModeEnabled: boolean;
  readonly briefingAcknowledged: boolean;
  readonly pausedCheckpointIds: readonly string[];
  readonly acceptedBanner: AcceptedCommandBanner | null;
  readonly missionCompleteDismissed: boolean;

  setGuidedModeEnabled: (enabled: boolean) => void;
  acknowledgeBriefing: () => void;
  markCheckpointPaused: (checkpointId: string) => void;
  setAcceptedBanner: (banner: AcceptedCommandBanner | null) => void;
  dismissMissionComplete: () => void;
  resetGuidedGameplay: () => void;
}

export const useGuidedGameplayStore = create<GuidedGameplayState>((set) => ({
  guidedModeEnabled: true,
  briefingAcknowledged: false,
  pausedCheckpointIds: [],
  acceptedBanner: null,
  missionCompleteDismissed: false,

  setGuidedModeEnabled: (guidedModeEnabled) => set({ guidedModeEnabled }),
  acknowledgeBriefing: () => set({ briefingAcknowledged: true }),
  markCheckpointPaused: (checkpointId) =>
    set((s) =>
      s.pausedCheckpointIds.includes(checkpointId)
        ? s
        : { pausedCheckpointIds: [...s.pausedCheckpointIds, checkpointId] }
    ),
  setAcceptedBanner: (acceptedBanner) => set({ acceptedBanner }),
  dismissMissionComplete: () => set({ missionCompleteDismissed: true }),
  resetGuidedGameplay: () =>
    set({
      briefingAcknowledged: false,
      pausedCheckpointIds: [],
      acceptedBanner: null,
      missionCompleteDismissed: false
    })
}));
