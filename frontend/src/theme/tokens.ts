export const THEME_TOKENS = {
  bg: '#07080A',
  panel: '#101216',
  secondary: '#171A20',
  border: '#242933',
  primary: '#B91C1C',
  accent: '#D97706',
  info: '#2563EB',
  danger: '#DC2626',
  warning: '#F59E0B',
  success: '#2E8B57',
  text: '#F3F4F6',
  muted: '#9CA3AF'
} as const;

export type ThemeMode = 'dark' | 'high-contrast';
