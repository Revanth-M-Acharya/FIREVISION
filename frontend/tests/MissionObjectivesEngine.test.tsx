import { fireEvent, render, screen } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { describe, expect, it } from 'vitest';
import { evaluateQnxAdvisorState } from '../src/components/tablet/advisor/QnxAdvisorEngine';
import { evaluateCommanderDecisionEngine } from '../src/components/tablet/decisions/CommanderDecisionEngine';
import type {
  FacilitySystemStates,
  IssuedCommandRecord
} from '../src/components/tablet/decisions/decisionTypes';
import { evaluateObjectiveDependencies } from '../src/components/tablet/mission/MissionDependencyEngine';
import { evaluateDynamicMissionState } from '../src/components/tablet/mission/MissionHistoryEngine';
import { buildScenarioObjectivesCatalog } from '../src/components/tablet/mission/MissionObjectiveEngine';
import { buildTabletOperationsModel } from '../src/components/tablet/tabletTeamModels';
import { getScenarioById } from '../src/director/ScenarioCatalog';
import CommanderTabletPage from '../src/pages/CommanderTabletPage';
import { generateScenarioArchive } from '../src/services/MockSnapshotProvider';
import { computeQnxOrchestrationState } from '../src/simulation/QnxOrchestrationEngine';
import { useCommanderDecisionStore } from '../src/state/useCommanderDecisionStore';
import { useScenarioDirectorStore } from '../src/state/useScenarioDirectorStore';

const BASE_SYSTEMS: FacilitySystemStates = {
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

function evaluateHelper(
  chapterIndex: number,
  missionElapsedS: number,
  systems: FacilitySystemStates,
  cmds: IssuedCommandRecord[]
) {
  const frames = generateScenarioArchive(30);
  const snapshot = frames[Math.min(frames.length - 1, Math.max(2, chapterIndex * 2 + 4))]!;
  const scenario = getScenarioById('battery-lab-fire');
  const qnx = computeQnxOrchestrationState(snapshot);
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
    chapterProgress: 0.5,
    missionElapsedS,
    operations,
    decisionState,
    issuedCommands: cmds,
    loggedExpiredCheckpoints: [],
    facilitySystems: systems,
    qnx,
    radioDelivered: [],
    missionStatus: 'CONTAINMENT',
    emergencyLevel: 'ORANGE'
  });

  return evaluateDynamicMissionState({
    scenario,
    chapterIndex,
    chapterProgress: 0.5,
    missionElapsedS,
    snapshot,
    decisionState,
    issuedCommands: cmds,
    facilitySystems: systems,
    radioDelivered: [],
    advisorState
  });
}

describe('Phase 12.7 — Dynamic Mission Objectives & Incident Evolution', () => {
  it('enforces safety dependency locks until electrical isolation and prerequisites complete', () => {
    const scenario = getScenarioById('battery-lab-fire');
    const catalog = buildScenarioObjectivesCatalog(scenario);
    const suppressObj = catalog.find((o) => o.id === 'obj-m7-suppress')!;

    const lockedCheck = evaluateObjectiveDependencies(
      suppressObj,
      new Set<string>(),
      BASE_SYSTEMS,
      [],
      scenario.id,
      6
    );
    expect(lockedCheck.isBlocked).toBe(true);
    expect(lockedCheck.dependencyReasons.some((r) => r.includes('electrical busbars'))).toBe(true);

    const unlockedCheck = evaluateObjectiveDependencies(
      suppressObj,
      new Set<string>(['obj-m3-electrical', 'obj-m5-protect-core']),
      { ...BASE_SYSTEMS, powerIsolated: true },
      [],
      scenario.id,
      6
    );
    expect(unlockedCheck.isBlocked).toBe(false);
    expect(unlockedCheck.prerequisitesMet).toBe(true);
  });

  it('tracks progression, simultaneous 7-team objectives, timeline buckets, dynamic events, and failures deterministically', () => {
    const state = evaluateHelper(
      6,
      78,
      { ...BASE_SYSTEMS, powerIsolated: true, fireDoorsSealed: true },
      []
    );

    expect(state.objectives.length).toBeGreaterThanOrEqual(12);
    expect(state.teamObjectives).toHaveLength(7);
    expect(state.completedObjectives.length).toBeGreaterThanOrEqual(1);
    expect(state.timeline.some((n) => n.phaseBucket === 'Past')).toBe(true);
    expect(state.timeline.some((n) => n.phaseBucket === 'Current')).toBe(true);
    expect(state.events.length).toBeGreaterThanOrEqual(4);
    expect(state.history.length).toBeGreaterThanOrEqual(1);

    // Verify newest event on top
    for (let i = 1; i < state.events.length; i++) {
      expect(state.events[i - 1]!.elapsedS).toBeGreaterThanOrEqual(state.events[i]!.elapsedS);
    }

    // Verify premature Restore Power while fires active triggers explicit failure
    const earlyPowerRestore: IssuedCommandRecord = {
      id: 'cmd-premature-power',
      issuedAtS: 75,
      issuedTimeLabel: '01:15',
      commander: 'Revanth Acharya',
      command: 'Restore Power',
      team: 'SECURITY',
      targetLabel: 'Main Bus',
      floorId: 1,
      cooldownUntilS: 80,
      executionDurationS: 5,
      status: 'Warning',
      qnxFeedback: 'Hazardous restoration',
      resultSummary: 'Energized active hazard zone'
    };
    const failState = evaluateHelper(6, 78, BASE_SYSTEMS, [earlyPowerRestore]);
    expect(
      failState.activeFailureReasons.some((r) => r.includes('FAILURE: Electrical power restored'))
    ).toBe(true);
    expect(failState.failedObjectives.some((o) => o.status === 'FAILED')).toBe(true);
  });

  it('renders Mission Objectives, Live Event Feed, and History inside CommanderTabletPage', () => {
    useScenarioDirectorStore.getState().setScenarioId('battery-lab-fire');
    useScenarioDirectorStore.getState().setPlaying(false);
    useCommanderDecisionStore.getState().resetCommanderDecisions();

    const snapshot = generateScenarioArchive(25)[14]!;
    render(
      <MemoryRouter>
        <CommanderTabletPage snapshot={snapshot} />
      </MemoryRouter>
    );

    const objTab = screen.getByRole('button', { name: /^Objectives/i });
    expect(objTab).toBeEnabled();
    fireEvent.click(objTab);

    expect(screen.getByRole('region', { name: /Mission Objectives Console/i })).toBeInTheDocument();
    expect(screen.getByText(/Overall Mission Progression/i)).toBeInTheDocument();
    expect(screen.getByText(/Simultaneous Team Objectives/i)).toBeInTheDocument();

    fireEvent.click(screen.getByRole('button', { name: /^Events/i }));
    expect(screen.getByRole('region', { name: /Mission Event Feed/i })).toBeInTheDocument();

    fireEvent.click(screen.getByRole('button', { name: /^History/i }));
    expect(screen.getByText(/Complete Mission Audit History/i)).toBeInTheDocument();
  });
});
