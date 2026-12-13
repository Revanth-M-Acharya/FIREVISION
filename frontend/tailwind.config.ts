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
          border: 'var(--fv-border)',
          primary: 'var(--fv-primary)',
          danger: 'var(--fv-danger)',
          warning: 'var(--fv-warning)',
          success: 'var(--fv-success)',
          text: 'var(--fv-text)',
          muted: 'var(--fv-muted)'
        }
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
