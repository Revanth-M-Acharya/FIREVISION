import { useState } from 'react';
import { useForm } from 'react-hook-form';
import { zodResolver } from '@hookform/resolvers/zod';
import { z } from 'zod';
import { Settings } from 'lucide-react';
import { StatusBadge } from '../components/StatusBadge';
import { useSettingsStore } from '../state/useSettingsStore';

const SettingsSchema = z.object({
  themeMode: z.enum(['dark', 'high-contrast']),
  reducedMotion: z.boolean(),
  fontScale: z.number().min(0.9).max(1.25),
  locale: z.enum(['en', 'es', 'fr']),
  defaultReplayRate: z.number().min(0.5).max(2),
  developerMode: z.boolean(),
  gatewayUrl: z.string().trim()
});

type SettingsFormValues = z.infer<typeof SettingsSchema>;

export default function SettingsPage() {
  const settings = useSettingsStore();
  const [savedNotice, setSavedNotice] = useState(false);

  const {
    register,
    handleSubmit,
    reset,
    formState: { errors }
  } = useForm<SettingsFormValues>({
    resolver: zodResolver(SettingsSchema),
    defaultValues: {
      themeMode: settings.themeMode,
      reducedMotion: settings.reducedMotion,
      fontScale: settings.fontScale,
      locale: settings.locale,
      defaultReplayRate: settings.defaultReplayRate,
      developerMode: settings.developerMode,
      gatewayUrl: settings.gatewayUrl
    }
  });

  const onSubmit = handleSubmit((values) => {
    settings.updateSettings(values);
    setSavedNotice(true);
  });

  return (
    <div className="mx-auto max-w-3xl space-y-4">
      <div className="flex items-center justify-between">
        <h1 className="flex items-center gap-2 text-base font-semibold text-fv-text">
          <Settings className="h-4 w-4 text-fv-primary" aria-hidden="true" />
          Operator Console Settings & Accessibility
        </h1>
        {savedNotice && <StatusBadge tone="success" label="Preferences Applied" />}
      </div>

      <form
        onSubmit={onSubmit}
        className="space-y-4 rounded-lg border border-fv-border bg-fv-panel p-5 text-xs shadow-fv-elevated"
      >
        <div className="grid grid-cols-1 gap-4 md:grid-cols-2">
          <div>
            <label htmlFor="themeMode" className="block font-medium text-fv-text">
              Theme Contrast Profile
            </label>
            <select
              id="themeMode"
              {...register('themeMode')}
              className="mt-1 w-full rounded border border-fv-border bg-fv-bg px-2.5 py-2 text-fv-text"
            >
              <option value="dark">Obsidian Command Dark (#07080A)</option>
              <option value="high-contrast">High Contrast (#000000 / AAA)</option>
            </select>
          </div>

          <div>
            <label htmlFor="locale" className="block font-medium text-fv-text">
              Operator Localization
            </label>
            <select
              id="locale"
              {...register('locale')}
              className="mt-1 w-full rounded border border-fv-border bg-fv-bg px-2.5 py-2 text-fv-text"
            >
              <option value="en">English (en-US)</option>
              <option value="es">Español (es-ES)</option>
              <option value="fr">Français (fr-FR)</option>
            </select>
          </div>

          <div>
            <label htmlFor="fontScale" className="block font-medium text-fv-text">
              UI Text Scale
            </label>
            <select
              id="fontScale"
              {...register('fontScale', { valueAsNumber: true })}
              className="mt-1 w-full rounded border border-fv-border bg-fv-bg px-2.5 py-2 text-fv-text"
            >
              <option value={1}>100% (Default Desktop)</option>
              <option value={1.125}>112.5% (Large Tactical)</option>
              <option value={1.25}>125% (Maximum Accessibility)</option>
            </select>
          </div>

          <div>
            <label htmlFor="defaultReplayRate" className="block font-medium text-fv-text">
              Default Replay Playback Rate
            </label>
            <select
              id="defaultReplayRate"
              {...register('defaultReplayRate', { valueAsNumber: true })}
              className="mt-1 w-full rounded border border-fv-border bg-fv-bg px-2.5 py-2 text-fv-text"
            >
              <option value={0.5}>0.5x Slow Inspection</option>
              <option value={1}>1.0x Real-Time</option>
              <option value={2}>2.0x Fast Review</option>
            </select>
          </div>
        </div>

        <div>
          <label htmlFor="gatewayUrl" className="block font-medium text-fv-text">
            Optional FastAPI Gateway URL (Empty = MockSimulation Provider)
          </label>
          <input
            id="gatewayUrl"
            type="text"
            {...register('gatewayUrl')}
            placeholder="http://127.0.0.1:8000"
            className="mt-1 w-full rounded border border-fv-border bg-fv-bg px-2.5 py-2 font-mono text-fv-text"
          />
          {errors.gatewayUrl && <p className="mt-1 text-fv-danger">{errors.gatewayUrl.message}</p>}
        </div>

        <div className="space-y-2 border-t border-fv-border pt-3">
          <label className="flex items-center gap-2">
            <input
              type="checkbox"
              {...register('reducedMotion')}
              className="h-4 w-4 accent-fv-primary"
            />
            <span>
              Reduce 3D particle/shader motion (respects WCAG 2.2.2 &amp; prefers-reduced-motion)
            </span>
          </label>

          <label className="flex items-center gap-2">
            <input
              type="checkbox"
              {...register('developerMode')}
              className="h-4 w-4 accent-fv-primary"
            />
            <span>Enable Developer Telemetry HUD (FPS monitor &amp; Mission Engine timings)</span>
          </label>
        </div>

        <div className="flex justify-end gap-2 pt-2">
          <button
            type="button"
            onClick={() => {
              settings.resetDefaults();
              reset({
                themeMode: 'dark',
                reducedMotion: false,
                fontScale: 1,
                locale: 'en',
                defaultReplayRate: 1,
                developerMode: false,
                gatewayUrl: ''
              });
              setSavedNotice(false);
            }}
            className="min-h-[32px] rounded border border-fv-border bg-fv-secondary px-3 py-1.5 text-fv-text transition-colors hover:bg-white/10 active:scale-[0.98]"
          >
            Reset Defaults
          </button>
          <button
            type="submit"
            className="min-h-[32px] rounded bg-fv-primary px-4 py-1.5 font-semibold text-white transition-colors hover:bg-red-700 active:scale-[0.98]"
          >
            Save Preferences
          </button>
        </div>
      </form>

      <section className="rounded-lg border border-fv-border bg-fv-panel p-4 text-xs shadow-fv-elevated">
        <h2 className="font-semibold text-fv-text">Keyboard Shortcuts</h2>
        <dl className="mt-2 grid grid-cols-2 gap-2 font-mono text-[11px] sm:grid-cols-4">
          <div>
            <dt className="text-fv-muted">Play / Pause</dt>
            <dd className="text-fv-text">Space</dd>
          </div>
          <div>
            <dt className="text-fv-muted">Step Frame Back/Fwd</dt>
            <dd className="text-fv-text">[ / ]</dd>
          </div>
          <div>
            <dt className="text-fv-muted">Reset Camera</dt>
            <dd className="text-fv-text">R</dd>
          </div>
          <div>
            <dt className="text-fv-muted">Switch Floor</dt>
            <dd className="text-fv-text">Alt + Up / Down</dd>
          </div>
        </dl>
      </section>
    </div>
  );
}
