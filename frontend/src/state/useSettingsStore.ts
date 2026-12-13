import { create } from 'zustand';
import type { ThemeMode } from '../theme/tokens';

export type LocaleCode = 'en' | 'es' | 'fr';

export interface SettingsValues {
  readonly themeMode: ThemeMode;
  readonly reducedMotion: boolean;
  readonly highContrastText: boolean;
  readonly fontScale: number;
  readonly locale: LocaleCode;
  readonly defaultReplayRate: number;
  readonly developerMode: boolean;
  readonly gatewayUrl: string;
}

interface SettingsState extends SettingsValues {
  updateSettings: (next: Partial<SettingsValues>) => void;
  resetDefaults: () => void;
}

function readQueryGatewayUrl(): string {
  if (typeof window === 'undefined') {
    return '';
  }
  const param = new URLSearchParams(window.location.search).get('gateway');
  return param ? param.trim() : '';
}

const DEFAULT_SETTINGS: SettingsValues = {
  themeMode: 'dark',
  reducedMotion: false,
  highContrastText: false,
  fontScale: 1,
  locale: 'en',
  defaultReplayRate: 1,
  developerMode: false,
  gatewayUrl: readQueryGatewayUrl()
};

export const useSettingsStore = create<SettingsState>((set) => ({
  ...DEFAULT_SETTINGS,
  updateSettings: (next) => set((s) => ({ ...s, ...next })),
  resetDefaults: () => set({ ...DEFAULT_SETTINGS })
}));
