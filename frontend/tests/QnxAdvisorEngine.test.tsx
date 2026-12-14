import { fireEvent, render, screen } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { describe, expect, it } from 'vitest';
import { evaluateQnxAdvisorState } from '../src/components/tablet/advisor/QnxAdvisorEngine';
import { evaluateCommanderDecisionEngine } from '../src/components/tablet/decisions/CommanderDecisionEngine';
import type {
  FacilitySystemStates,
  IssuedCommandRecord
} from '../src/components/tablet/decisions/decisionTypes';
import { buildTabletOperationsModel } from '../src/components/tablet/tabletTeamModels';
import { getScenarioById } from '../src/director/ScenarioCatalog';
import { computeQnxOrchestrationState } from '../src/simulation/QnxOrchestrationEngine';
import CommanderTabletPage from '../src/pages/CommanderTabletPage';
import { generateScenarioArchive } from '../src/services/MockSnapshotProvider';
import { useCommanderDecisionStore } from '../src/state/useCommanderDecisionStore';
import { useScenarioDirectorStore } from '../src/state/useScenarioDirectorStore';

const DEFAULT_SYSTEMS: FacilitySystemStates = {
  fireDoorsSealed: false,
  lockedZones: [],
  dampersClosed: false,
  ventilationOpen: false,
  positivePressureActive: false,
  hvacShutdown: false,
  sprinklersEnabled: false,
  powerIsolated: false,
  safeZonesDeclared: []
};

describe('Phase 12.6 — AI Command Assistant (QNX Tactical Advisor)', () => {
  it('evaluates live building analysis, team readiness, recommendations, predictions, and mission intelligence deterministically', () => {
    const frames = generateScenarioArchive(30);
    const snapshot = frames[16]!;
    const scenario = getScenarioById('battery-fire');
    const qnx = computeQnxOrchestrationState(snapshot);
    const operations = buildTabletOperationsModel(snapshot, scenario, 4, 52, [], qnx);
    const decisionState = evaluateCommanderDecisionEngine({
      scenario,
      missionElapsedS: 52,
      issuedCommands: [],
      decidedCheckpointIds: {},
      operations,
      snapshot
    });

    const advisor = evaluateQnxAdvisorState({
      snapshot,
      scenario,
      chapterIndex: 4,
      chapterProgress: 0.5,
      missionElapsedS: 52,
      operations,
      decisionState,
      issuedCommands: [],
      loggedExpiredCheckpoints: [],
      facilitySystems: DEFAULT_SYSTEMS,
      qnx,
      radioDelivered: [],
      missionStatus: 'EVACUATION',
      emergencyLevel: 'ORANGE'
    });

    expect(advisor.buildingAnalysis.escapeRoutesTotal).toBe(snapshot.building.exits.length);
    expect(advisor.teamEvaluations).toHaveLength(7);
    expect(
      advisor.teamEvaluations.every((t) => ['GOOD', 'WARNING', 'CRITICAL'].includes(t.riskLevel))
    ).toBe(true);
    expect(advisor.recommendation.alternatives.length).toBeGreaterThanOrEqual(2);
    expect(advisor.recommendation.reasoningPoints.length).toBeGreaterThanOrEqual(2);
    expect(advisor.predictions.timeline.map((p) => p.offsetLabel)).toEqual([
      '30 sec',
      '60 sec',
      '90 sec',
      '120 sec'
    ]);
    for (const pt of advisor.predictions.timeline) {
      expect(pt.recommendedRiskPct).toBeLessThanOrEqual(pt.noActionRiskPct);
    }
    expect(advisor.missionIntelligence.powerGrid).toBe('ENERGIZED');
    expect(advisor.missionIntelligence.sensorHealth).toContain('NOMINAL');
  });

  it('scores optimal, suboptimal, acceptable, and missed commander decisions accurately', () => {
    const frames = generateScenarioArchive(30);
    const snapshot = frames[14]!;
    const scenario = getScenarioById('battery-fire');
    const qnx = computeQnxOrchestrationState(snapshot);
    const operations = buildTabletOperationsModel(snapshot, scenario, 3, 0.5, [], qnx);
    const decisionState = evaluateCommanderDecisionEngine({
      scenario,
      missionElapsedS: 10,
      issuedCommands: [],
      decidedCheckpointIds: {},
      operations,
      snapshot
    });

    const firstCp = decisionState.checkpoints[0]!;
    const qnxOpt = firstCp.options.find((o) => o.followsQnx) ?? firstCp.options[0]!;
    const issued: IssuedCommandRecord[] = [
      {
        id: 'cmd-1',
        issuedAtS: 12,
        issuedTimeLabel: '00:12',
        commander: 'Revanth Acharya',
        command: qnxOpt.command,
        team: qnxOpt.team,
        targetLabel: qnxOpt.targetLabel,
        floorId: qnxOpt.floorId,
        checkpointId: firstCp.id,
        cooldownUntilS: 20,
        executionDurationS: 10,
        status: 'Accepted',
        qnxFeedback: qnxOpt.feedbackText,
        resultSummary: qnxOpt.resultText
      },
      {
        id: 'cmd-2',
        issuedAtS: 22,
        issuedTimeLabel: '00:22',
        commander: 'Revanth Acharya',
        command: 'Hold Position',
        team: 'CHARLIE TEAM',
        targetLabel: 'Bay A',
        floorId: 1,
        cooldownUntilS: 28,
        executionDurationS: 6,
        status: 'Warning',
        qnxFeedback: 'Suboptimal staging delay',
        resultSummary: 'Crew held at exterior threshold'
      }
    ];

    const secondCp = decisionState.checkpoints[1]!;
    const advisor = evaluateQnxAdvisorState({
      snapshot,
      scenario,
      chapterIndex: 3,
      chapterProgress: 0.5,
      missionElapsedS: 45,
      operations,
      decisionState,
      issuedCommands: issued,
      loggedExpiredCheckpoints: secondCp ? [secondCp.id] : [],
      facilitySystems: DEFAULT_SYSTEMS,
      qnx,
      radioDelivered: [],
      missionStatus: 'CONTAINMENT',
      emergencyLevel: 'ORANGE'
    });

    expect(advisor.decisionReviews.some((r) => r.analysis === 'Optimal Decision')).toBe(true);
    expect(advisor.decisionReviews.some((r) => r.analysis === 'Suboptimal Delay')).toBe(true);
    if (secondCp) {
      expect(advisor.decisionReviews.some((r) => r.analysis === 'No Commander Response')).toBe(
        true
      );
    }
  });

  it('renders QNX Tactical Advisor read-only inside CommanderTabletPage without chatbot inputs', () => {
    useScenarioDirectorStore.getState().setScenarioId('battery-fire');
    useScenarioDirectorStore.getState().setPlaying(false);
    useCommanderDecisionStore.getState().resetCommanderDecisions();

    const snapshot = generateScenarioArchive(20)[10]!;
    render(
      <MemoryRouter>
        <CommanderTabletPage snapshot={snapshot} />
      </MemoryRouter>
    );

    const advisorTab = screen.getByRole('button', { name: /^Advisor$/i });
    expect(advisorTab).toBeEnabled();
    fireEvent.click(advisorTab);

    const panel = screen.getByRole('region', { name: /QNX Tactical Advisor/i });
    expect(panel).toBeInTheDocument();
    expect(screen.getByText(/ADVISORY ONLY • COMMANDER DECIDES/i)).toBeInTheDocument();
    expect(screen.getByText(/QNX Primary Recommendation/i)).toBeInTheDocument();
    expect(screen.getByText(/QNX Predictive Hazard Trajectory/i)).toBeInTheDocument();
    expect(screen.getByText(/Mission Summary Intelligence/i)).toBeInTheDocument();
    // Ensure zero chatbot textboxes exist inside the Advisor module
    expect(panel.querySelectorAll('input[type="text"], textarea').length).toBe(0);
  });
});
