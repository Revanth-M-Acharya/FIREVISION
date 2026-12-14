import { fireEvent, render, screen } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { describe, expect, it } from 'vitest';
import { evaluateQnxAdvisorState } from '../src/components/tablet/advisor/QnxAdvisorEngine';
import { evaluateCommanderDecisionEngine } from '../src/components/tablet/decisions/CommanderDecisionEngine';
import type { FacilitySystemStates } from '../src/components/tablet/decisions/decisionTypes';
import {
  buildGuidedCheckpointPackage,
  buildMissionBriefingModel
} from '../src/components/tablet/gameplay/GuidedTacticalDirector';
import { evaluateDynamicMissionState } from '../src/components/tablet/mission/MissionHistoryEngine';
import { buildTabletOperationsModel } from '../src/components/tablet/tabletTeamModels';
import { evaluateMissionRadioState } from '../src/director/radio/MissionRadioEngine';
import { getScenarioById } from '../src/director/ScenarioCatalog';
import CommanderTabletPage from '../src/pages/CommanderTabletPage';
import { generateScenarioArchive } from '../src/services/MockSnapshotProvider';
import { computeQnxOrchestrationState } from '../src/simulation/QnxOrchestrationEngine';
import { useCommanderDecisionStore } from '../src/state/useCommanderDecisionStore';
import { useGuidedGameplayStore } from '../src/state/useGuidedGameplayStore';
import { useScenarioDirectorStore } from '../src/state/useScenarioDirectorStore';

const DEFAULT_SYS: FacilitySystemStates = {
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

describe('Phase 13.1 — Guided Tactical Gameplay Loop', () => {
  it('builds Mission Briefing and Guided Checkpoint Package deterministically', () => {
    const frames = generateScenarioArchive(30);
    const snapshot = frames[14]!;
    const scenario = getScenarioById('battery-lab-fire');
    const chapter = scenario.chapters[2]!;
    const qnx = computeQnxOrchestrationState(snapshot);
    const radioState = evaluateMissionRadioState({
      scenario,
      missionElapsedS: 26,
      snapshot,
      acknowledgedIds: new Set(),
      readIds: new Set()
    });
    const operations = buildTabletOperationsModel(
      snapshot,
      scenario,
      2,
      26,
      radioState.delivered,
      qnx
    );
    const decisionState = evaluateCommanderDecisionEngine({
      scenario,
      missionElapsedS: 26,
      issuedCommands: [],
      decidedCheckpointIds: {},
      operations,
      snapshot
    });
    const advisorState = evaluateQnxAdvisorState({
      snapshot,
      scenario,
      chapterIndex: 2,
      chapterProgress: 0.5,
      missionElapsedS: 26,
      operations,
      decisionState,
      issuedCommands: [],
      loggedExpiredCheckpoints: [],
      facilitySystems: DEFAULT_SYS,
      qnx,
      radioDelivered: radioState.delivered,
      missionStatus: 'HAZARD DETECTED',
      emergencyLevel: 'ORANGE'
    });
    const missionState = evaluateDynamicMissionState({
      scenario,
      chapterIndex: 2,
      chapterProgress: 0.5,
      missionElapsedS: 26,
      snapshot,
      decisionState,
      issuedCommands: [],
      facilitySystems: DEFAULT_SYS,
      radioDelivered: radioState.delivered,
      advisorState
    });

    const briefing = buildMissionBriefingModel(
      scenario,
      'Revanth Acharya',
      operations,
      missionState
    );
    expect(briefing.initialDeployment).toHaveLength(7);
    expect(briefing.buildingName).toBe('ASTRAFORGE AMC-01');

    const cp = decisionState.activeCheckpoint ?? decisionState.checkpoints[0]!;
    const pkg = buildGuidedCheckpointPackage(
      cp,
      scenario,
      chapter,
      26,
      snapshot,
      advisorState,
      radioState,
      decisionState,
      missionState
    );

    expect(pkg.evidenceChain.map((e) => e.sensorType)).toEqual([
      'THERMAL SENSOR',
      'SMOKE SENSOR',
      'GAS SENSOR',
      'PRESSURE SENSOR',
      'POWER SENSOR',
      'CAMERA AI'
    ]);
    expect(pkg.choices.length).toBeGreaterThanOrEqual(3);
    expect(pkg.choices.some((c) => c.isRecommended)).toBe(true);
    expect(pkg.qnxAssessment.confidencePct).toBeGreaterThan(0);
  });

  it('guides Commander through Briefing -> Auto-Pause Checkpoint -> Choice Resume -> Mission Complete', () => {
    window.sessionStorage.setItem('firevision_qnx_tablet_booted', '1');
    useScenarioDirectorStore.getState().setScenarioId('battery-lab-fire');
    useScenarioDirectorStore.getState().setChapterIndex(0);
    useScenarioDirectorStore.getState().setPlaying(false);
    useCommanderDecisionStore.getState().resetCommanderDecisions();
    useGuidedGameplayStore.getState().resetGuidedGameplay();

    const frames = generateScenarioArchive(30);
    const snapshot = frames[14]!;

    const { rerender } = render(
      <MemoryRouter>
        <CommanderTabletPage snapshot={snapshot} />
      </MemoryRouter>
    );

    // Step A: Mission Briefing -> BEGIN MISSION starts StoryClock
    expect(screen.getByRole('region', { name: /Mission Briefing/i })).toBeInTheDocument();
    fireEvent.click(screen.getByRole('button', { name: /BEGIN MISSION/i }));
    expect(useScenarioDirectorStore.getState().playing).toBe(true);

    // Step B: Advance into active Checkpoint #1 during playback -> auto-pauses & opens Guided Incident Card
    useScenarioDirectorStore.setState({ chapterIndex: 2, chapterProgress: 0.4, playing: true });
    rerender(
      <MemoryRouter>
        <CommanderTabletPage snapshot={snapshot} />
      </MemoryRouter>
    );

    expect(useScenarioDirectorStore.getState().playing).toBe(false);
    expect(screen.getByLabelText(/Digital Twin Incident Focus Overlay/i)).toBeInTheDocument();
    expect(screen.getByRole('region', { name: /Guided Tactical Checkpoint/i })).toBeInTheDocument();
    expect(screen.getByText(/Progressive Sensor Evidence/i)).toBeInTheDocument();

    // Reveal all evidence and choose Option A
    const revealBtn = screen.queryByRole('button', { name: /Reveal All/i });
    if (revealBtn) fireEvent.click(revealBtn);
    expect(screen.getByText('CAMERA AI')).toBeInTheDocument();

    const recommendedBadge = screen.getByText('Recommended');
    fireEvent.click(recommendedBadge.closest('button')!);

    expect(
      screen.getByRole('status', { name: /Command Accepted Confirmation/i })
    ).toBeInTheDocument();
    expect(useScenarioDirectorStore.getState().playing).toBe(true);

    // Step C: Advance to Mission Complete -> freezes simulation and shows Mission Complete overlay
    useScenarioDirectorStore.setState({ chapterIndex: 9, chapterProgress: 0.99, playing: true });
    rerender(
      <MemoryRouter>
        <CommanderTabletPage snapshot={snapshot} />
      </MemoryRouter>
    );

    expect(useScenarioDirectorStore.getState().playing).toBe(false);
    expect(
      screen.getByRole('region', { name: /Mission Complete Summary Overlay/i })
    ).toBeInTheDocument();
  });
});
