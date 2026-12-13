import { lazy, Suspense, useEffect } from 'react';
import { Route, Routes, useLocation } from 'react-router-dom';
import type { ReplayAdapter } from '../services/ReplayAdapter';
import type { DigitalTwinSnapshot } from '../types/snapshot';

const DashboardPage = lazy(() => import('../pages/DashboardPage'));
const GuidePage = lazy(() => import('../pages/GuidePage'));
const BlackBoxPage = lazy(() => import('../pages/BlackBoxPage'));
const AnalyticsPage = lazy(() => import('../pages/AnalyticsPage'));
const SettingsPage = lazy(() => import('../pages/SettingsPage'));
const AboutPage = lazy(() => import('../pages/AboutPage'));

const ROUTE_TITLES: Readonly<Record<string, string>> = {
  '/': 'Command Center | FireVision',
  '/blackbox': 'Black Box Replay | FireVision',
  '/analytics': 'Analytics | FireVision',
  '/guide': 'Operator Guide | FireVision',
  '/settings': 'Settings | FireVision',
  '/about': 'About | FireVision'
};

interface AppRoutesProps {
  readonly snapshot: DigitalTwinSnapshot;
  readonly replayAdapter: ReplayAdapter;
}

export function AppRoutes({ snapshot, replayAdapter }: AppRoutesProps) {
  const { pathname } = useLocation();

  useEffect(() => {
    document.title = ROUTE_TITLES[pathname] ?? 'FireVision — Operator Command Center';
  }, [pathname]);

  return (
    <Suspense
      fallback={
        <div role="status" className="p-6 text-xs text-fv-muted">
          Loading workspace module…
        </div>
      }
    >
      <Routes>
        <Route path="/" element={<DashboardPage snapshot={snapshot} />} />
        <Route path="/guide" element={<GuidePage snapshot={snapshot} />} />
        <Route
          path="/blackbox"
          element={<BlackBoxPage snapshot={snapshot} replayAdapter={replayAdapter} />}
        />
        <Route
          path="/analytics"
          element={<AnalyticsPage snapshot={snapshot} replayAdapter={replayAdapter} />}
        />
        <Route path="/settings" element={<SettingsPage />} />
        <Route path="/about" element={<AboutPage snapshot={snapshot} />} />
      </Routes>
    </Suspense>
  );
}
