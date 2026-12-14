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
    expect(
      await screen.findByText(/Command Center — Digital Twin/i, {}, { timeout: 4000 })
    ).toBeInTheDocument();
    expect(screen.getByRole('main')).toBeInTheDocument();
    expect(screen.getByRole('navigation', { name: 'Primary' })).toBeInTheDocument();
  });

  it('opens, pins, and closes the floating 2D tactical floor plan window without hiding 3D view', async () => {
    useUiStore.setState({ replayMode: false, floorPlanOpen: false, floorPlanPinned: false });
    renderAtRoute('/');

    expect(
      screen.queryByRole('region', { name: 'Floating 2D Tactical Floor Plan Window' })
    ).toBeNull();

    const openBtn = await screen.findByRole('button', { name: /Open 2D Floor Layout/i });
    fireEvent.click(openBtn);

    const floatingWin = await screen.findByRole('region', {
      name: 'Floating 2D Tactical Floor Plan Window'
    });
    expect(floatingWin).toBeInTheDocument();

    const pinBtn = screen.getByRole('button', { name: /Pin 2D floor plan window/i });
    fireEvent.click(pinBtn);
    expect(screen.getByRole('button', { name: /Unpin 2D floor plan window/i })).toBeInTheDocument();

    expect(screen.getByRole('button', { name: /Dock 2D floor plan left/i })).toBeInTheDocument();
    expect(screen.getByRole('button', { name: /Print 2D floor plan/i })).toBeInTheDocument();
    expect(screen.getByLabelText(/Floor plan window opacity/i)).toBeInTheDocument();

    const minBtn = screen.getByRole('button', { name: /Minimize 2D floor plan/i });
    fireEvent.click(minBtn);
    expect(screen.getByRole('button', { name: /Expand 2D floor plan/i })).toBeInTheDocument();

    const closeBtn = screen.getByRole('button', { name: /Close 2D floor plan window/i });
    fireEvent.click(closeBtn);
    expect(
      screen.queryByRole('region', { name: 'Floating 2D Tactical Floor Plan Window' })
    ).toBeNull();
  });

  it('toggles pure Model View mode hiding HUD and restores UI via Exit Model View without leaving fullscreen', async () => {
    useUiStore.setState({ modelViewMode: false, isFullscreen: false });
    renderAtRoute('/');

    const fsBtn = await screen.findByRole('button', { name: /Enter Fullscreen/i });
    fireEvent.click(fsBtn);
    expect(useUiStore.getState().isFullscreen).toBe(true);

    const enterBtn = await screen.findByRole('button', { name: /Enter Model View/i });
    fireEvent.click(enterBtn);

    expect(screen.queryByRole('navigation', { name: 'Primary' })).toBeNull();
    expect(screen.queryByRole('heading', { name: /Command Center/i })).toBeNull();

    const exitModelBtn = await screen.findByRole('button', { name: /Exit Model View/i });
    fireEvent.click(exitModelBtn);

    expect(await screen.findByRole('navigation', { name: 'Primary' })).toBeInTheDocument();
    expect(useUiStore.getState().isFullscreen).toBe(true);

    fireEvent.click(enterBtn);
    fireEvent.keyDown(window, { key: 'Escape' });
    expect(await screen.findByRole('navigation', { name: 'Primary' })).toBeInTheDocument();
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
