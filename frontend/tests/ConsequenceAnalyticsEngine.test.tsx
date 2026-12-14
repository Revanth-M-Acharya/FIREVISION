import { fireEvent, render, screen } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { describe, expect, it } from 'vitest';
import { evaluateQnxAdvisorState } from '../src/components/tablet/advisor/QnxAdvisorEngine';
import { evaluateCommanderConsequences } from '../src/components/tablet/analytics/ConsequenceEngine';
import { evaluateCommanderDecisionEngine } from '../src/components/tablet/decisions/CommanderDecisionEngine';
import type {
  FacilitySystemStates,
  IssuedCommandRecord
} from '../src/components/tablet/decisions/decisionTypes';
import { evaluateDynamicMissionState } from '../src/components/tablet/mission/MissionHistoryEngine';
import { buildTabletOperationsModel } from '../src/components/tablet/tabletTeamModels';
import { getScenarioById } from '../src/director/ScenarioCatalog';
import CommanderTabletPage from '../src/pages/CommanderTabletPage';
import { generateScenarioArchive } from '../src/services/MockSnapshotProvider';
import { computeQnxOrchestrationState } from '../src/simulation/QnxOrchestrationEngine';
import { useCommanderDecisionStore } from '../src/state/useCommanderDecisionStore';
import { useScenarioDirectorStore } from '../src/state/useScenarioDirectorStore';

const BASE_SYSTEMS: FacilitySystemStates = {
  fireDoorsSealed: true,
  lockedZones: ['Thermal Lab 201'],
  dampersClosed: true,
  ventilationOpen: false,
  positivePressureActive: false,
  hvacShutdown: true,
  sprinklersEnabled: true,
  powerIsolated: true,
  safeZonesDeclared: ['Exterior Assembly A']
};

function runConsequenceEval(
  cmds: IssuedCommandRecord[],
  expiredIds: string[],
  systems: FacilitySystemStates
) {
  const frames = generateScenarioArchive(30);
  const snapshot = frames[18]!;
  const scenario = getScenarioById('battery-lab-fire');
  const qnx = computeQnxOrchestrationState(snapshot);
  const operations = buildTabletOperationsModel(snapshot, scenario, 5, 65, [], qnx);
  const decisionState = evaluateCommanderDecisionEngine({
    scenario,
    missionElapsedS: 65,
    issuedCommands: cmds,
    decidedCheckpointIds: {},
    operations,
    snapshot
  });
  const advisorState = evaluateQnxAdvisorState({
    snapshot,
    scenario,
    chapterIndex: 5,
    chapterProgress: 0.5,
    missionElapsedS: 65,
    operations,
    decisionState,
    issuedCommands: cmds,
    loggedExpiredCheckpoints: expiredIds,
    facilitySystems: systems,
    qnx,
    radioDelivered: [],
    missionStatus: 'SUPPRESSION',
    emergencyLevel: 'ORANGE'
  });
  const missionState = evaluateDynamicMissionState({
    scenario,
    chapterIndex: 5,
    chapterProgress: 0.5,
    missionElapsedS: 65,
    snapshot,
    decisionState,
    issuedCommands: cmds,
    facilitySystems: systems,
    radioDelivered: [],
    advisorState
  });

  return evaluateCommanderConsequences({
    scenario,
    missionElapsedS: 65,
    snapshot,
    operations,
    decisionState,
    issuedCommands: cmds,
    loggedExpiredCheckpoints: expiredIds,
    facilitySystems: systems,
    radioDelivered: [],
    advisorState,
    missionState
  });
}

describe('Phase 12.8 — Multi-Outcome Mission Logic & Consequence Engine', () => {
  it('computes higher outcome score and mission health for optimal QNX decisions than delayed/poor decisions', () => {
    const frames = generateScenarioArchive(30);
    const snapshot = frames[18]!;
    const scenario = getScenarioById('battery-lab-fire');
    const qnx = computeQnxOrchestrationState(snapshot);
    const operations = buildTabletOperationsModel(snapshot, scenario, 5, 65, [], qnx);
    const decisionState = evaluateCommanderDecisionEngine({
      scenario,
      missionElapsedS: 65,
      issuedCommands: [],
      decidedCheckpointIds: {},
      operations,
      snapshot
    });

    const cp0 = decisionState.checkpoints[0]!;
    const optimalOpt = cp0.options.find((o) => o.followsQnx) ?? cp0.options[0]!;
    const optimalCmd: IssuedCommandRecord = {
      id: 'cmd-opt-1',
      issuedAtS: cp0.triggerElapsedS + 4,
      issuedTimeLabel: '00:22',
      commander: 'Revanth Acharya',
      command: optimalOpt.command,
      team: optimalOpt.team,
      targetLabel: optimalOpt.targetLabel,
      floorId: optimalOpt.floorId,
      checkpointId: cp0.id,
      cooldownUntilS: 40,
      executionDurationS: 10,
      status: 'Accepted',
      qnxFeedback: optimalOpt.feedbackText,
      resultSummary: optimalOpt.resultText
    };

    const goodAnalytics = runConsequenceEval([optimalCmd], [], BASE_SYSTEMS);

    const poorCmd: IssuedCommandRecord = {
      id: 'cmd-poor-1',
      issuedAtS: cp0.triggerElapsedS + 28,
      issuedTimeLabel: '01:05',
      commander: 'Revanth Acharya',
      command: 'Restore Power',
      team: 'SECURITY',
      targetLabel: 'Main Bus',
      floorId: 1,
      cooldownUntilS: 80,
      executionDurationS: 6,
      status: 'Warning',
      qnxFeedback: 'Suboptimal hazardous power restoration',
      resultSummary: 'Energized compartment while fire active'
    };

    const poorAnalytics = runConsequenceEval(
      [poorCmd],
      [cp0.id, decisionState.checkpoints[1]?.id ?? 'cp-2'],
      {
        ...BASE_SYSTEMS,
        powerIsolated: false,
        fireDoorsSealed: false,
        dampersClosed: false
      }
    );

    expect(goodAnalytics.outcome.compositeScore).toBeGreaterThan(
      poorAnalytics.outcome.compositeScore
    );
    expect(goodAnalytics.health.overallMissionStabilityPct).toBeGreaterThan(
      poorAnalytics.health.overallMissionStabilityPct
    );
    expect(goodAnalytics.impacts[0]!.scoreDelta).toBe(45);
    expect(poorAnalytics.impacts.some((i) => i.scoreDelta < 0)).toBe(true);
    expect(poorAnalytics.outcome.failureCount).toBeGreaterThan(0);
    expect(goodAnalytics.resources.waterUsageL).toBeGreaterThan(0);
    expect(goodAnalytics.commandTimeline.length).toBeGreaterThanOrEqual(1);
  });

  it('renders Mission Analytics dashboard tabs cleanly inside CommanderTabletPage', () => {
    useScenarioDirectorStore.getState().setScenarioId('battery-lab-fire');
    useScenarioDirectorStore.getState().setPlaying(false);
    useCommanderDecisionStore.getState().resetCommanderDecisions();

    const snapshot = generateScenarioArchive(25)[16]!;
    render(
      <MemoryRouter>
        <CommanderTabletPage snapshot={snapshot} />
      </MemoryRouter>
    );

    const analyticsTab = screen.getByRole('button', { name: /^Analytics/i });
    expect(analyticsTab).toBeEnabled();
    fireEvent.click(analyticsTab);

    expect(
      screen.getByRole('region', { name: /Mission Analytics & Consequence Console/i })
    ).toBeInTheDocument();
    expect(screen.getByText(/Mission Health & Command Evaluation/i)).toBeInTheDocument();
    expect(screen.getByText(/QNX Causal Consequence Analysis/i)).toBeInTheDocument();

    fireEvent.click(screen.getByRole('button', { name: /^Impacts/i }));
    expect(screen.getByText(/Commander Decision Impact Cards/i)).toBeInTheDocument();

    fireEvent.click(screen.getByRole('button', { name: /^Timeline/i }));
    expect(
      screen.getByRole('region', { name: /Command Consequence Timeline/i })
    ).toBeInTheDocument();

    fireEvent.click(screen.getByRole('button', { name: /^Metrics & Resources/i }));
    expect(screen.getByText(/Live Consequence & Safety Metrics/i)).toBeInTheDocument();
    expect(screen.getByText(/Resource Consumption & Mission Capacity/i)).toBeInTheDocument();
  });
});
