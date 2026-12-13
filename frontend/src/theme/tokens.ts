export const THEME_TOKENS = {
  bg: '#0B0F14',
  panel: '#12171F',
  secondary: '#1B222C',
  border: '#27313F',
  primary: '#1976D2',
  danger: '#E53935',
  warning: '#FFB300',
  success: '#43A047',
  text: '#F5F5F5',
  muted: '#A9B2BD'
} as const;

export type ThemeMode = 'dark' | 'high-contrast';
