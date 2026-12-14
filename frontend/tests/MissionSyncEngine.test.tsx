import { fireEvent, render, screen } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { describe, expect, it } from 'vitest';
import { evaluateQnxAdvisorState } from '../src/components/tablet/advisor/QnxAdvisorEngine';
import { evaluateCommanderDecisionEngine } from '../src/components/tablet/decisions/CommanderDecisionEngine';
import type {
  FacilitySystemStates,
  IssuedCommandRecord
} from '../src/components/tablet/decisions/decisionTypes';
import { evaluateDynamicMissionState } from '../src/components/tablet/mission/MissionHistoryEngine';
import { deriveMissionLogEntries } from '../src/components/tablet/tabletSyncSelectors';
import { buildTabletOperationsModel } from '../src/components/tablet/tabletTeamModels';
import {
  deriveSynchronizedSnapshot,
  validateMissionSynchronization
} from '../src/director/MissionSyncEngine';
import { evaluateMissionRadioState } from '../src/director/radio/MissionRadioEngine';
import { getScenarioById } from '../src/director/ScenarioCatalog';
import CommanderTabletPage from '../src/pages/CommanderTabletPage';
import { generateScenarioArchive } from '../src/services/MockSnapshotProvider';
import { computeQnxOrchestrationState } from '../src/simulation/QnxOrchestrationEngine';
import { useCommanderDecisionStore } from '../src/state/useCommanderDecisionStore';
import { useGuidedGameplayStore } from '../src/state/useGuidedGameplayStore';
import { useScenarioDirectorStore } from '../src/state/useScenarioDirectorStore';

const BASE_SYS: FacilitySystemStates = {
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

describe('Phase 13.2 — Complete Movie <-> Commander Synchronization', () => {
  it('projects Commander facility and team commands onto derived DigitalTwinSnapshot without mutating source', () => {
    const baseSnapshot = generateScenarioArchive(25)[16]!;
    const originalOpenDoors = baseSnapshot.building.doors.filter(
      (d) => d.fireRated && d.open
    ).length;

    const cmds: IssuedCommandRecord[] = [
      {
        id: 'cmd-sync-1',
        issuedAtS: 20,
        issuedTimeLabel: '00:20',
        commander: 'Revanth Acharya',
        command: 'Dispatch Team',
        team: 'ALPHA TEAM',
        targetLabel: 'Thermal Lab 201',
        floorId: 2,
        cooldownUntilS: 30,
        executionDurationS: 10,
        status: 'Accepted',
        qnxFeedback: 'Alpha en route',
        resultSummary: 'Dispatched'
      }
    ];

    const synced = deriveSynchronizedSnapshot(
      baseSnapshot,
      { ...BASE_SYS, fireDoorsSealed: true, sprinklersEnabled: true },
      cmds
    );

    expect(synced.building.doors.filter((d) => d.fireRated && d.open)).toHaveLength(0);
    expect(synced.building.zones.every((z) => z.isolated)).toBe(true);
    // Original snapshot remains untouched
    expect(baseSnapshot.building.doors.filter((d) => d.fireRated && d.open).length).toBe(
      originalOpenDoors
    );
  });

  it('validates 1:1 StoryClock synchronization and detects drift or duplicates', () => {
    const snapshot = generateScenarioArchive(25)[14]!;
    const scenario = getScenarioById('battery-lab-fire');
    const qnx = computeQnxOrchestrationState(snapshot);
    const radioState = evaluateMissionRadioState({
      scenario,
      missionElapsedS: 42,
      snapshot,
      acknowledgedIds: new Set(),
      readIds: new Set()
    });
    const operations = buildTabletOperationsModel(
      snapshot,
      scenario,
      3,
      42,
      radioState.delivered,
      qnx
    );
    const decisionState = evaluateCommanderDecisionEngine({
      scenario,
      missionElapsedS: 42,
      issuedCommands: [],
      decidedCheckpointIds: {},
      operations,
      snapshot
    });
    const advisorState = evaluateQnxAdvisorState({
      snapshot,
      scenario,
      chapterIndex: 3,
      chapterProgress: 0.5,
      missionElapsedS: 42,
      operations,
      decisionState,
      issuedCommands: [],
      loggedExpiredCheckpoints: [],
      facilitySystems: BASE_SYS,
      qnx,
      radioDelivered: radioState.delivered,
      missionStatus: 'CONTAINMENT',
      emergencyLevel: 'ORANGE'
    });
    const missionState = evaluateDynamicMissionState({
      scenario,
      chapterIndex: 3,
      chapterProgress: 0.5,
      missionElapsedS: 42,
      snapshot,
      decisionState,
      issuedCommands: [],
      facilitySystems: BASE_SYS,
      radioDelivered: radioState.delivered,
      advisorState
    });
    const missionLog = deriveMissionLogEntries(scenario, 3, 42, snapshot);

    const nominalReport = validateMissionSynchronization({
      scenario,
      chapterIndex: 3,
      missionElapsedS: 42,
      snapshot,
      decisionState,
      radioState,
      missionState,
      missionLog,
      issuedCommands: []
    });

    expect(nominalReport.synchronized).toBe(true);
    expect(nominalReport.checksPassed).toBe(nominalReport.checksTotal);

    // Duplicate log detection check
    const dupReport = validateMissionSynchronization({
      scenario,
      chapterIndex: 3,
      missionElapsedS: 42,
      snapshot,
      decisionState,
      radioState,
      missionState,
      missionLog: [...missionLog, missionLog[0]!],
      issuedCommands: []
    });
    expect(dupReport.synchronized).toBe(false);
    expect(dupReport.warnings.some((w) => w.includes('Duplicate'))).toBe(true);
  });

  it('pauses Narration automatically when paused or at checkpoint and displays 6/6 Sync Verified badge', () => {
    window.sessionStorage.setItem('firevision_qnx_tablet_booted', '1');
    useScenarioDirectorStore.getState().setScenarioId('battery-lab-fire');
    useScenarioDirectorStore.getState().setChapterIndex(0);
    useScenarioDirectorStore.getState().setPlaying(false);
    useCommanderDecisionStore.getState().resetCommanderDecisions();
    useGuidedGameplayStore.getState().resetGuidedGameplay();

    const snapshot = generateScenarioArchive(25)[14]!;
    render(
      <MemoryRouter>
        <CommanderTabletPage snapshot={snapshot} />
      </MemoryRouter>
    );

    expect(useScenarioDirectorStore.getState().voicePaused).toBe(true);
    expect(screen.getByText(/MOVIE ↔ TABLET SYNCED \(6\/6\)/i)).toBeInTheDocument();

    fireEvent.click(screen.getByRole('button', { name: /BEGIN MISSION/i }));
    expect(useScenarioDirectorStore.getState().playing).toBe(true);
    expect(useScenarioDirectorStore.getState().voicePaused).toBe(false);
  });
});
