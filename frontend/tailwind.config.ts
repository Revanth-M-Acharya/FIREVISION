import type { Config } from 'tailwindcss';

const config: Config = {
  content: ['./index.html', './src/**/*.{ts,tsx}'],
  darkMode: 'class',
  theme: {
    extend: {
      colors: {
        fv: {
          bg: 'var(--fv-bg)',
          panel: 'var(--fv-panel)',
          secondary: 'var(--fv-secondary)',
          surface: 'var(--fv-surface)',
          border: 'var(--fv-border)',
          primary: 'var(--fv-primary)',
          accent: 'var(--fv-accent)',
          info: 'var(--fv-info)',
          danger: 'var(--fv-danger)',
          warning: 'var(--fv-warning)',
          success: 'var(--fv-success)',
          text: 'var(--fv-text)',
          muted: 'var(--fv-muted)'
        }
      },
      boxShadow: {
        'fv-elevated': '0 12px 36px -8px rgba(0, 0, 0, 0.72), 0 0 0 1px rgba(255, 255, 255, 0.06)'
      },
      fontFamily: {
        sans: ['Inter', 'IBM Plex Sans', 'system-ui', '-apple-system', 'sans-serif'],
        mono: ['IBM Plex Mono', 'ui-monospace', 'SFMono-Regular', 'monospace']
      }
    }
  },
  plugins: []
};

export default config;
