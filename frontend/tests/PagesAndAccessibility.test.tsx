import { fireEvent, render, screen } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { describe, expect, it } from 'vitest';
import { CommandShell } from '../src/layouts/CommandShell';
import { AppProviders } from '../src/providers/AppProviders';
import { AppRoutes } from '../src/routes/AppRoutes';
import { generateScenarioArchive } from '../src/services/MockSnapshotProvider';
import { ReplayAdapter } from '../src/services/ReplayAdapter';
import { useUiStore } from '../src/state/useUiStore';

function renderAtRoute(route: string) {
  const frames = generateScenarioArchive(15);
  const replayAdapter = new ReplayAdapter(frames);
  const snapshot = frames[10]!;

  return render(
    <AppProviders>
      <MemoryRouter initialEntries={[route]}>
        <CommandShell snapshot={snapshot}>
          <AppRoutes snapshot={snapshot} replayAdapter={replayAdapter} />
        </CommandShell>
      </MemoryRouter>
    </AppProviders>
  );
}

describe('FireVision Pages, Accessibility & Safety Locks', () => {
  it('renders Command Center with skip link, simulated data badge, and synchronized floor selector', async () => {
    useUiStore.setState({ replayMode: false, selectedFloorId: 2 });
    renderAtRoute('/');

    expect(screen.getByText('Skip to main content')).toBeInTheDocument();
    expect(screen.getByText('SIMULATED DATA (SOFTWARE-ONLY)')).toBeInTheDocument();
    expect(await screen.findByText(/Command Center — Digital Twin/i)).toBeInTheDocument();
    expect(screen.getByRole('main')).toBeInTheDocument();
    expect(screen.getByRole('navigation', { name: 'Primary' })).toBeInTheDocument();
  });

  it('enforces read-only replay lockout on advisory recommendation buttons', async () => {
    useUiStore.setState({ replayMode: true, rightPanelTab: 'advisories' });
    renderAtRoute('/');

    const notice = await screen.findByText(/Read-Only Replay Active/i);
    expect(notice).toBeInTheDocument();
    const approveButtons = screen.getAllByRole('button', { name: /Approve/i });
    expect(approveButtons[0]).toBeDisabled();
  });

  it('renders Guide, Black Box, Analytics, Settings, and About routes', async () => {
    for (const [route, heading] of [
      ['/guide', /Interactive Operator & Architecture Guide/i],
      ['/blackbox', /Emergency Black Box/i],
      ['/analytics', /Operational Analytics/i],
      ['/settings', /Operator Console Settings/i],
      ['/about', /About FireVision Operator Platform/i]
    ] as const) {
      const { unmount } = renderAtRoute(route);
      expect(await screen.findByRole('heading', { name: heading })).toBeInTheDocument();
      unmount();
    }
  });

  it('allows searching documentation in Guide', async () => {
    renderAtRoute('/guide');
    const searchInput = await screen.findByLabelText(/Search Documentation/i);
    fireEvent.change(searchInput, { target: { value: 'FVMR' } });
    expect(
      screen.getByRole('heading', { name: /Black Box Replay & Integrity Verification/i })
    ).toBeInTheDocument();
  });
});
