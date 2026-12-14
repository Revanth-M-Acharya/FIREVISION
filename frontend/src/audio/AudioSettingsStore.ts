import { create } from 'zustand';

export interface AudioSettingsState {
  readonly audioEnabled: boolean;
  readonly muted: boolean;
  readonly masterVolume: number;
  readonly musicVolume: number;
  readonly voiceVolume: number;
  readonly radioVolume: number;
  readonly ambientVolume: number;
  readonly captionsEnabled: boolean;
  readonly subtitlesEnabled: boolean;

  setAudioEnabled: (enabled: boolean) => void;
  setMuted: (muted: boolean) => void;
  setMasterVolume: (vol: number) => void;
  setMusicVolume: (vol: number) => void;
  setVoiceVolume: (vol: number) => void;
  setRadioVolume: (vol: number) => void;
  setAmbientVolume: (vol: number) => void;
  setCaptionsEnabled: (enabled: boolean) => void;
  setSubtitlesEnabled: (enabled: boolean) => void;
  resetAudioSettings: () => void;
}

const clampVol = (v: number) => Math.max(0, Math.min(1, Number.isFinite(v) ? v : 0.7));

export const useAudioSettingsStore = create<AudioSettingsState>((set) => ({
  audioEnabled: false,
  muted: false,
  masterVolume: 0.75,
  musicVolume: 0.45,
  voiceVolume: 0.85,
  radioVolume: 0.8,
  ambientVolume: 0.4,
  captionsEnabled: true,
  subtitlesEnabled: true,

  setAudioEnabled: (audioEnabled) => set({ audioEnabled }),
  setMuted: (muted) => set({ muted }),
  setMasterVolume: (v) => set({ masterVolume: clampVol(v) }),
  setMusicVolume: (v) => set({ musicVolume: clampVol(v) }),
  setVoiceVolume: (v) => set({ voiceVolume: clampVol(v) }),
  setRadioVolume: (v) => set({ radioVolume: clampVol(v) }),
  setAmbientVolume: (v) => set({ ambientVolume: clampVol(v) }),
  setCaptionsEnabled: (captionsEnabled) => set({ captionsEnabled }),
  setSubtitlesEnabled: (subtitlesEnabled) => set({ subtitlesEnabled }),
  resetAudioSettings: () =>
    set({
      audioEnabled: false,
      muted: false,
      masterVolume: 0.75,
      musicVolume: 0.45,
      voiceVolume: 0.85,
      radioVolume: 0.8,
      ambientVolume: 0.4,
      captionsEnabled: true,
      subtitlesEnabled: true
    })
}));
