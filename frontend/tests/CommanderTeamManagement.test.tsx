import { fireEvent, render, screen } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { describe, expect, it } from 'vitest';
import { buildTabletOperationsModel } from '../src/components/tablet/tabletTeamModels';
import { getScenarioById } from '../src/director/ScenarioCatalog';
import CommanderTabletPage from '../src/pages/CommanderTabletPage';
import { generateScenarioArchive } from '../src/services/MockSnapshotProvider';
import { computeQnxOrchestrationState } from '../src/simulation/QnxOrchestrationEngine';
import { useScenarioDirectorStore } from '../src/state/useScenarioDirectorStore';

describe('Phase 12.4 — Team Management System (Human Responders Only)', () => {
  it('models all 7 human response teams, 10 resources, read-only assignments, and medical state without robots', () => {
    const frames = generateScenarioArchive(40);
    const snap = frames[22]!;
    const scenario = getScenarioById('battery-lab-fire');
    const qnx = computeQnxOrchestrationState(snap);

    const model = buildTabletOperationsModel(snap, scenario, 5, 68, [], qnx);

    const teams = new Set(model.responders.map((r) => r.team));
    expect(teams).toEqual(
      new Set([
        'ALPHA TEAM',
        'BRAVO TEAM',
        'CHARLIE TEAM',
        'HAZMAT TEAM',
        'EMS TEAM',
        'POLICE',
        'SECURITY'
      ])
    );
    expect(model.responders.some((r) => /robot|drone|uav/i.test(r.name))).toBe(false);
    expect(model.resources).toHaveLength(10);
    expect(model.assignments.length).toBeGreaterThanOrEqual(7);
    expect(model.medical.medicalTimeline.length).toBeGreaterThanOrEqual(2);
    expect(model.telemetry.activeTeams).toBe(7);
  });

  it('renders Teams + Unit Inspector, Assignments, Resources, Medical, Tactical Overlays, and Global Search inside CommanderTabletPage', () => {
    const frames = generateScenarioArchive(40);
    const snap = frames[22]!;
    useScenarioDirectorStore.getState().restartScenario();
    useScenarioDirectorStore.setState({
      scenarioId: 'battery-lab-fire',
      chapterIndex: 5,
      chapterProgress: 0.4
    });

    render(
      <MemoryRouter>
        <CommanderTabletPage snapshot={snap} />
      </MemoryRouter>
    );

    // Zero robot UI allowed in Commander Tablet
    expect(screen.queryByRole('button', { name: 'Robots' })).toBeNull();

    // Verify all 10 tactical map overlay toggles exist
    for (const overlay of [
      'Show Teams',
      'Show Hazards',
      'Show Fire',
      'Show Smoke',
      'Show Gas',
      'Show Medical',
      'Show Cameras',
      'Show Sensors',
      'Show Exits',
      'Show Safe Zones'
    ]) {
      expect(screen.getByRole('button', { name: overlay })).toBeInTheDocument();
    }

    // Switch to Teams & inspect a responder
    fireEvent.click(screen.getByRole('button', { name: /^Teams/i }));
    expect(
      screen.getByRole('region', { name: 'Emergency Team Management Console' })
    ).toBeInTheDocument();
    expect(screen.getByLabelText('Unit Inspector')).toBeInTheDocument();

    fireEvent.change(screen.getByLabelText('Filter by team'), {
      target: { value: 'HAZMAT TEAM' }
    });
    expect(screen.getAllByText(/Dr\. N\. Rao/i).length).toBeGreaterThan(0);

    // Switch to Assignments, Resources, and Medical panels cleanly
    fireEvent.click(screen.getByRole('button', { name: /^Assignments/i }));
    expect(
      screen.getByRole('region', { name: 'Assignment Queue (Read-Only)' })
    ).toBeInTheDocument();

    fireEvent.click(screen.getByRole('button', { name: /^Resources/i }));
    expect(
      screen.getByRole('region', { name: 'Emergency Resource Management' })
    ).toBeInTheDocument();

    fireEvent.click(screen.getByRole('button', { name: /^Medical/i }));
    expect(
      screen.getByRole('region', { name: 'Medical Operations Panel (Read-Only)' })
    ).toBeInTheDocument();

    // Global search locates responder and opens Teams view cleanly
    const globalSearch = screen.getByLabelText('Global Tactical Search');
    fireEvent.change(globalSearch, { target: { value: 'Alvarez' } });
    const resultBtn = screen.getByRole('button', { name: /Alvarez/i });
    fireEvent.click(resultBtn);
    expect(
      screen.getByRole('region', { name: 'Emergency Team Management Console' })
    ).toBeInTheDocument();
  });
});
