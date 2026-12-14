export const THEME_TOKENS = {
  bg: '#07080A',
  panel: '#101216',
  secondary: '#171A20',
  surface: '#0B0D12',
  border: 'rgba(255, 255, 255, 0.08)',
  borderStrong: 'rgba(255, 255, 255, 0.14)',
  primary: '#B91C1C',
  accent: '#D97706',
  info: '#2563EB',
  danger: '#DC2626',
  warning: '#F59E0B',
  success: '#2E8B57',
  text: '#F3F4F6',
  muted: '#9CA3AF'
} as const;

export const SPACING_TOKENS = {
  cardPadding: '0.875rem',
  subcardPadding: '0.5rem',
  gridGap: '0.625rem',
  sectionGap: '0.625rem'
} as const;

export const RADIUS_TOKENS = {
  card: '0.5rem',
  subcard: '0.375rem',
  control: '0.25rem',
  pill: '9999px'
} as const;

export const ELEVATION_TOKENS = {
  card: '0 12px 36px -8px rgba(0, 0, 0, 0.72), 0 0 0 1px rgba(255, 255, 255, 0.06)',
  glass: '0 18px 44px -10px rgba(0, 0, 0, 0.82), inset 0 1px 0 rgba(255, 255, 255, 0.05)'
} as const;

export type ThemeMode = 'dark' | 'high-contrast';
