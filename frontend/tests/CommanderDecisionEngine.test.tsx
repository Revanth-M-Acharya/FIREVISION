import { fireEvent, render, screen } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { describe, expect, it } from 'vitest';
import {
  evaluateCommanderDecisionEngine,
  validateResourceAvailability
} from '../src/components/tablet/decisions/CommanderDecisionEngine';
import { buildScenarioDecisionCheckpoints } from '../src/components/tablet/decisions/ScenarioDecisionCheckpoints';
import { buildTabletOperationsModel } from '../src/components/tablet/tabletTeamModels';
import { getScenarioById, SCENARIO_CATALOG } from '../src/director/ScenarioCatalog';
import CommanderTabletPage from '../src/pages/CommanderTabletPage';
import { generateScenarioArchive } from '../src/services/MockSnapshotProvider';
import { computeQnxOrchestrationState } from '../src/simulation/QnxOrchestrationEngine';
import { useCommanderDecisionStore } from '../src/state/useCommanderDecisionStore';
import { useScenarioDirectorStore } from '../src/state/useScenarioDirectorStore';

describe('Phase 12.5 — Interactive Decision Engine', () => {
  it('provides 5 deterministic checkpoints for every scenario and handles timer expiration', () => {
    const frames = generateScenarioArchive(40);
    const snap = frames[14]!;
    const qnx = computeQnxOrchestrationState(snap);

    for (const sc of SCENARIO_CATALOG) {
      const cps = buildScenarioDecisionCheckpoints(sc);
      expect(cps).toHaveLength(5);
      expect(cps[0]!.qnxRecommendation.confidencePct).toBeGreaterThanOrEqual(90);
    }

    const scenario = getScenarioById('battery-lab-fire');
    const ops = buildTabletOperationsModel(scenario ? snap : snap, scenario, 1, 15, [], qnx);

    // Trigger checkpoint #1 at t=15 (trigger=14, window=18 -> remaining ~17s)
    const activeEval = evaluateCommanderDecisionEngine({
      scenario,
      missionElapsedS: 15,
      issuedCommands: [],
      decidedCheckpointIds: {},
      operations: ops,
      snapshot: snap
    });
    expect(activeEval.activeCheckpoint?.order).toBe(1);
    expect(activeEval.remainingWindowS).toBe(17);

    // Advance past window (t=33 > 14+18) -> marks checkpoint expired
    const expiredEval = evaluateCommanderDecisionEngine({
      scenario,
      missionElapsedS: 33,
      issuedCommands: [],
      decidedCheckpointIds: {},
      operations: ops,
      snapshot: snap
    });
    expect(expiredEval.expiredCheckpointIds).toContain(`${scenario.id}-dec-1`);

    // Resource validation passes when feed nominal
    expect(validateResourceAvailability('SCBA', ops, snap).ok).toBe(true);
  });

  it('executes commands cleanly, enforces cooldown/busy states, updates Map/Radio/History, and resets cleanly', () => {
    const frames = generateScenarioArchive(40);
    const snap = frames[14]!;

    useScenarioDirectorStore.getState().restartScenario();
    useCommanderDecisionStore.getState().resetCommanderDecisions();
    useScenarioDirectorStore.setState({
      scenarioId: 'battery-lab-fire',
      chapterIndex: 1,
      chapterProgress: 0.3
    });

    render(
      <MemoryRouter>
        <CommanderTabletPage snapshot={snap} />
      </MemoryRouter>
    );

    // Map command bar allows Dispatch Team directly from map
    const mapDispatchBtn = screen.getByRole('button', { name: 'Dispatch Team' });
    fireEvent.click(mapDispatchBtn);
    expect(useCommanderDecisionStore.getState().issuedCommands).toHaveLength(1);
    // Issuing Dispatch puts ALPHA TEAM on busy/cooldown so button disables immediately (spam prevented)
    expect(mapDispatchBtn).toBeDisabled();

    // Open Decisions tab -> execute active QNX recommended choice for Decision #1 (BRAVO TEAM)
    fireEvent.click(screen.getByRole('button', { name: /^Decisions/i }));
    expect(
      screen.getByRole('region', { name: 'Commander Decision Engine Console' })
    ).toBeInTheDocument();
    expect(screen.getByLabelText('Active Decision Checkpoint')).toBeInTheDocument();

    const choiceBtn = screen.getByRole('button', { name: /Dispatch Bravo Check/i });
    fireEvent.click(choiceBtn);

    expect(useCommanderDecisionStore.getState().issuedCommands).toHaveLength(2);
    expect(screen.getByLabelText('Mission Command History')).toBeInTheDocument();

    // Reset clears Command History, checkpoints, and restores teams cleanly
    fireEvent.click(screen.getByRole('button', { name: 'Reset Simulation' }));
    expect(useCommanderDecisionStore.getState().issuedCommands).toHaveLength(0);
    expect(Object.keys(useCommanderDecisionStore.getState().decidedCheckpoints)).toHaveLength(0);
  });
});
