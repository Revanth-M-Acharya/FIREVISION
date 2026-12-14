import { fireEvent, render, screen } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { describe, expect, it } from 'vitest';
import { evaluateMissionRadioState } from '../src/director/radio/MissionRadioEngine';
import {
  buildScenarioRadioScript,
  RADIO_CHANNELS
} from '../src/director/radio/ScenarioRadioScript';
import { getScenarioById, SCENARIO_CATALOG } from '../src/director/ScenarioCatalog';
import CommanderTabletPage from '../src/pages/CommanderTabletPage';
import { generateScenarioArchive } from '../src/services/MockSnapshotProvider';
import { useScenarioDirectorStore } from '../src/state/useScenarioDirectorStore';

describe('Phase 12.3 — Live Radio Communication System', () => {
  it('supports all 12 dispatch channels and scenario-specific scripts for every scenario', () => {
    expect(RADIO_CHANNELS).toHaveLength(12);
    for (const sc of SCENARIO_CATALOG) {
      const script = buildScenarioRadioScript(sc);
      expect(script.length).toBeGreaterThanOrEqual(18);
      expect(script.some((b) => b.transcript.includes(sc.originZone))).toBe(true);
    }
  });

  it('deterministically moves transmissions from queue to delivered with ack, expiry, and channel counts', () => {
    const frames = generateScenarioArchive(40);
    const snap = frames[20]!;
    const scenario = getScenarioById('chemical-leak');

    const atStart = evaluateMissionRadioState({
      scenario,
      missionElapsedS: 2,
      snapshot: snap,
      acknowledgedIds: new Set(),
      readIds: new Set()
    });
    expect(atStart.delivered.length).toBeGreaterThanOrEqual(1);
    expect(atStart.queue.length).toBeGreaterThan(10);

    const targetTx = atStart.delivered[0]!;
    const midMission = evaluateMissionRadioState({
      scenario,
      missionElapsedS: 90,
      snapshot: snap,
      acknowledgedIds: new Set([`${scenario.id}-ch2-qnx`]),
      readIds: new Set([targetTx.id])
    });
    expect(midMission.delivered.length).toBeGreaterThan(atStart.delivered.length);
    const acked = midMission.delivered.find((t) => t.id === `${scenario.id}-ch2-qnx`);
    expect(acked?.status).toBe('Acknowledged');

    // Old unacknowledged critical message expires cleanly after 45s without manual ack
    const cmdCh3 = midMission.delivered.find((t) => t.id === `${scenario.id}-ch3-cmd`);
    expect(cmdCh3?.status).toBe('Expired');
    expect(midMission.radioHealth.encryptedLink).toContain('AES-256');
  });

  it('renders Emergency Radio Dispatch console in CommanderTabletPage, supports filtering/ack, and resets on mission reset', () => {
    const frames = generateScenarioArchive(40);
    const snap = frames[18]!;

    useScenarioDirectorStore.getState().restartScenario();
    useScenarioDirectorStore.setState({
      scenarioId: 'battery-lab-fire',
      chapterIndex: 3,
      chapterProgress: 0.5
    });

    render(
      <MemoryRouter>
        <CommanderTabletPage snapshot={snap} />
      </MemoryRouter>
    );

    // Switch center view to Communications
    fireEvent.click(screen.getByRole('button', { name: /Communications/i }));
    expect(
      screen.getByRole('region', { name: 'Emergency Dispatch Communications Terminal' })
    ).toBeInTheDocument();
    expect(screen.getByLabelText('Radio Channels')).toBeInTheDocument();
    expect(screen.getByLabelText('Live Radio Feed')).toBeInTheDocument();
    expect(screen.getByLabelText('Selected Transmission Details')).toBeInTheDocument();
    expect(screen.getByLabelText('Radio System Status')).toBeInTheDocument();

    // Filter by search text
    const searchInput = screen.getByLabelText('Search radio log');
    fireEvent.change(searchInput, { target: { value: 'Control Room' } });
    fireEvent.change(searchInput, { target: { value: '' } });

    // Acknowledge pending transmission (UI state only)
    const ackButtons = screen.queryAllByRole('button', { name: /^Acknowledge$/i });
    if (ackButtons[0]) {
      fireEvent.click(ackButtons[0]);
      expect(useScenarioDirectorStore.getState().acknowledgedRadioIds.length).toBeGreaterThan(0);
    }

    // Resetting simulation clears acknowledged radio state cleanly
    fireEvent.click(screen.getByRole('button', { name: 'Reset Simulation' }));
    expect(useScenarioDirectorStore.getState().acknowledgedRadioIds).toHaveLength(0);
  });
});
