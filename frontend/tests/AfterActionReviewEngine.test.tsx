import { fireEvent, render, screen } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { describe, expect, it } from 'vitest';
import { evaluateAfterActionReview } from '../src/components/tablet/aar/MissionReportEngine';
import { evaluateCommanderCertification } from '../src/components/tablet/aar/CertificationEngine';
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

const FULL_SYSTEMS: FacilitySystemStates = {
  fireDoorsSealed: true,
  lockedZones: ['Thermal Lab 201'],
  dampersClosed: true,
  ventilationOpen: true,
  positivePressureActive: true,
  hvacShutdown: true,
  sprinklersEnabled: true,
  powerIsolated: true,
  safeZonesDeclared: ['Exterior Assembly A']
};

function runAarEvaluation(cmds: IssuedCommandRecord[], expired: string[], chapterIndex = 8) {
  const frames = generateScenarioArchive(30);
  const snapshot = frames[Math.min(frames.length - 1, 20)]!;
  const scenario = getScenarioById('battery-lab-fire');
  const qnx = computeQnxOrchestrationState(snapshot);
  const missionElapsedS = chapterIndex * 14;
  const operations = buildTabletOperationsModel(
    snapshot,
    scenario,
    chapterIndex,
    missionElapsedS,
    [],
    qnx
  );
  const decisionState = evaluateCommanderDecisionEngine({
    scenario,
    missionElapsedS,
    issuedCommands: cmds,
    decidedCheckpointIds: {},
    operations,
    snapshot
  });
  const advisorState = evaluateQnxAdvisorState({
    snapshot,
    scenario,
    chapterIndex,
    chapterProgress: 0.7,
    missionElapsedS,
    operations,
    decisionState,
    issuedCommands: cmds,
    loggedExpiredCheckpoints: expired,
    facilitySystems: FULL_SYSTEMS,
    qnx,
    radioDelivered: [],
    missionStatus: 'RESCUE',
    emergencyLevel: 'YELLOW'
  });
  const missionState = evaluateDynamicMissionState({
    scenario,
    chapterIndex,
    chapterProgress: 0.7,
    missionElapsedS,
    snapshot,
    decisionState,
    issuedCommands: cmds,
    facilitySystems: FULL_SYSTEMS,
    radioDelivered: [],
    advisorState
  });
  const analytics = evaluateCommanderConsequences({
    scenario,
    missionElapsedS,
    snapshot,
    operations,
    decisionState,
    issuedCommands: cmds,
    loggedExpiredCheckpoints: expired,
    facilitySystems: FULL_SYSTEMS,
    radioDelivered: [],
    advisorState,
    missionState
  });

  return evaluateAfterActionReview({
    scenario,
    commanderName: 'Revanth Acharya',
    missionElapsedS,
    snapshot,
    operations,
    decisionState,
    issuedCommands: cmds,
    loggedExpiredCheckpoints: expired,
    facilitySystems: FULL_SYSTEMS,
    radioDelivered: [],
    advisorState,
    missionState,
    analytics
  });
}

describe('Phase 12.9 — Mission Scoring, After Action Review & Commander Performance', () => {
  it('computes 0-1000 mission score, grades, 10 category scores, insights, 11 badges, replay, heatmap, and certification', () => {
    const scenario = getScenarioById('battery-lab-fire');
    const frames = generateScenarioArchive(30);
    const snapshot = frames[18]!;
    const qnx = computeQnxOrchestrationState(snapshot);
    const operations = buildTabletOperationsModel(snapshot, scenario, 5, 60, [], qnx);
    const decisionState = evaluateCommanderDecisionEngine({
      scenario,
      missionElapsedS: 60,
      issuedCommands: [],
      decidedCheckpointIds: {},
      operations,
      snapshot
    });

    const cp0 = decisionState.checkpoints[0]!;
    const opt0 = cp0.options.find((o) => o.followsQnx) ?? cp0.options[0]!;
    const goodCmd: IssuedCommandRecord = {
      id: 'cmd-aar-1',
      issuedAtS: cp0.triggerElapsedS + 3,
      issuedTimeLabel: '00:21',
      commander: 'Revanth Acharya',
      command: opt0.command,
      team: opt0.team,
      targetLabel: opt0.targetLabel,
      floorId: opt0.floorId,
      checkpointId: cp0.id,
      cooldownUntilS: 40,
      executionDurationS: 10,
      status: 'Accepted',
      qnxFeedback: opt0.feedbackText,
      resultSummary: opt0.resultText
    };

    const aar = runAarEvaluation([goodCmd], [], 8);

    expect(aar.scoring.missionScore).toBeGreaterThanOrEqual(500);
    expect(aar.scoring.missionScore).toBeLessThanOrEqual(1000);
    expect(['S+', 'S', 'A+', 'A', 'B', 'C', 'D', 'FAIL']).toContain(aar.grade.grade);
    expect(aar.insights.strengths).toHaveLength(5);
    expect(aar.insights.improvements).toHaveLength(5);
    expect(aar.badges).toHaveLength(11);
    expect(aar.zoneHeatmap).toHaveLength(5);
    expect(aar.decisionAudit.length).toBe(1);
    expect(aar.replayTimeline.length).toBeGreaterThanOrEqual(2);
    expect(aar.report.exportPlainText).toContain('ICS AFTER ACTION REPORT');

    // Verify penalized failure lowers score compared to clean run
    const penalizedAar = runAarEvaluation(
      [
        {
          ...goodCmd,
          id: 'cmd-aar-bad',
          command: 'Restore Power',
          status: 'Warning',
          checkpointId: undefined
        }
      ],
      ['cp-exp-1', 'cp-exp-2'],
      8
    );
    expect(penalizedAar.scoring.missionScore).toBeLessThan(aar.scoring.missionScore);

    // Certification progression scaling
    const certSenior = evaluateCommanderCertification(
      aar.scoring,
      {
        objectives: [],
        currentObjectives: [],
        upcomingObjectives: [],
        completedObjectives: Array.from({ length: 8 }),
        failedObjectives: [],
        priorityQueue: [],
        teamObjectives: [],
        events: [],
        timeline: [],
        history: [],
        overallProgressPct: 80,
        totalScoreDelta: 500,
        activeFailureReasons: []
      } as never,
      2
    );
    expect([
      'Senior Commander',
      'Incident Commander',
      'Chief Commander',
      'Master Commander'
    ]).toContain(certSenior.currentLevel);
  });

  it('renders After Action Review and Printable Mission Report inside CommanderTabletPage', () => {
    useScenarioDirectorStore.getState().setScenarioId('battery-lab-fire');
    useScenarioDirectorStore.getState().setPlaying(false);
    useCommanderDecisionStore.getState().resetCommanderDecisions();

    const snapshot = generateScenarioArchive(25)[18]!;
    render(
      <MemoryRouter>
        <CommanderTabletPage snapshot={snapshot} />
      </MemoryRouter>
    );

    const aarBtn = screen.getByRole('button', { name: /^After Action Review$/i });
    expect(aarBtn).toBeEnabled();
    fireEvent.click(aarBtn);

    expect(
      screen.getByRole('region', { name: /After Action Review Console/i })
    ).toBeInTheDocument();
    expect(screen.getByText(/ICS Command Evaluation Score/i)).toBeInTheDocument();
    expect(screen.getByText(/10-Category ICS Performance Breakdown/i)).toBeInTheDocument();

    fireEvent.click(screen.getByRole('button', { name: /^Replay & Heatmap/i }));
    expect(screen.getByRole('slider', { name: /Scrub AAR Timeline Replay/i })).toBeInTheDocument();
    expect(screen.getByText(/Mission Incident Zone Heatmap Summary/i)).toBeInTheDocument();

    fireEvent.click(screen.getByRole('button', { name: /^Insights & Badges/i }));
    expect(screen.getByText(/Top 5 Command Strengths/i)).toBeInTheDocument();
    expect(screen.getByText(/Mission Achievement Badges/i)).toBeInTheDocument();

    const reportBtn = screen.getByRole('button', { name: /^Mission Report$/i });
    expect(reportBtn).toBeEnabled();
    fireEvent.click(reportBtn);

    expect(screen.getByRole('region', { name: /Printable Mission Report/i })).toBeInTheDocument();
    expect(screen.getByRole('button', { name: /Copy Export Text/i })).toBeInTheDocument();
  });
});
