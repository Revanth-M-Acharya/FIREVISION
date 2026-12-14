import { fireEvent, render, screen } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { describe, expect, it } from 'vitest';
import { buildTabletTacticalData } from '../src/components/tablet/buildTabletTacticalData';
import {
  deriveEmergencyLevel,
  deriveMissionLogEntries,
  deriveMissionStatus
} from '../src/components/tablet/tabletSyncSelectors';
import type { TacticalEntityKind } from '../src/components/tablet/tabletTypes';
import { getScenarioById } from '../src/director/ScenarioCatalog';
import { computeScenarioElapsedSeconds } from '../src/director/StoryClock';
import CommanderTabletPage from '../src/pages/CommanderTabletPage';
import { generateScenarioArchive } from '../src/services/MockSnapshotProvider';
import { useScenarioDirectorStore } from '../src/state/useScenarioDirectorStore';
import { useUiStore } from '../src/state/useUiStore';

describe('Phase 12.1 — Commander Tablet UI Foundation', () => {
  it('builds selectable entities across all required CAD building, hazard, unit, and equipment categories', () => {
    const frames = generateScenarioArchive(25);
    const snapshot = frames[18]!;
    const data = buildTabletTacticalData(snapshot, 2, snapshot.firefighters[0]?.id ?? null);

    const presentKinds = new Set(data.allEntities.map((e) => e.kind));
    const requiredKinds: TacticalEntityKind[] = [
      'Room',
      'Corridor',
      'Door',
      'Stair',
      'Elevator',
      'Exit',
      'Fire',
      'Smoke',
      'Gas',
      'Medical',
      'Firefighter',
      'HazMat',
      'Security',
      'Civilian',
      'Police',
      'EMS',
      'Sensor',
      'Valve',
      'HVAC',
      'Camera',
      'Extinguisher',
      'Hydrant',
      'Sprinkler',
      'RadioTower'
    ];

    for (const kind of requiredKinds) {
      expect(presentKinds.has(kind)).toBe(true);
    }
    expect(data.floorSummaries.length).toBe(snapshot.building.floors.length);
  });

  it('renders synchronized split-screen 3D twin and rugged Commander Tablet with placeholder dock', () => {
    useScenarioDirectorStore.getState().restartScenario();
    useUiStore.setState({ selectedFloorId: 2, selectedRoomId: null });
    const frames = generateScenarioArchive(20);
    const snapshot = frames[14]!;

    render(
      <MemoryRouter>
        <CommanderTabletPage snapshot={snapshot} />
      </MemoryRouter>
    );

    // Split screen panes
    expect(
      screen.getByRole('region', { name: 'Synchronized Factory Simulation View' })
    ).toBeInTheDocument();
    expect(
      screen.getByRole('region', { name: 'Incident Commander Tactical Tablet' })
    ).toBeInTheDocument();

    // Header, Navigator, Tactical Map, Overview, Placeholder Dock, Status Bar
    expect(screen.getByLabelText('Commander Tablet Hardware Header')).toBeInTheDocument();
    expect(screen.getByLabelText('Mini Building Navigator')).toBeInTheDocument();
    expect(screen.getByLabelText('Interactive Tactical Building Map')).toBeInTheDocument();
    expect(screen.getByLabelText('Situation Overview')).toBeInTheDocument();
    expect(screen.getByLabelText('Commander Tablet Navigation Dock')).toBeInTheDocument();
    expect(
      screen.getByRole('status', { name: 'Commander Tablet Synchronization Status Bar' })
    ).toBeInTheDocument();

    // Commander header details
    expect(screen.getByText('PROJECT FIREVISION')).toBeInTheDocument();
    expect(screen.getByText('QNX Neutrino RTOS')).toBeInTheDocument();
    expect(screen.getByText('Revanth Acharya')).toBeInTheDocument();

    // Phase 12.9 active operational views + disabled future dock items
    for (const label of ['Settings']) {
      const btn = screen.getByRole('button', { name: label });
      expect(btn).toBeDisabled();
    }
    for (const label of [
      'Decisions',
      'Teams',
      'Assignments',
      'Resources',
      'Medical',
      'Communications',
      'Map',
      'Advisor',
      'Objectives',
      'Analytics',
      'After Action Review',
      'Mission Report'
    ]) {
      expect(screen.getByRole('button', { name: new RegExp(`^${label}`, 'i') })).toBeEnabled();
    }

    // Floor synchronization works (Floor label 'G' corresponds to floorId 1)
    fireEvent.click(screen.getByRole('button', { name: 'Select Floor G' }));
    expect(useUiStore.getState().selectedFloorId).toBe(1);

    // Selecting a room on the CAD map displays read-only details and updates UI store
    const floor1Rooms = snapshot.building.rooms.filter((r) => r.floorId === 1);
    if (floor1Rooms[0]) {
      const roomBtn = screen.getByRole('button', { name: `Room ${floor1Rooms[0].label}` });
      fireEvent.click(roomBtn);
      expect(useUiStore.getState().selectedRoomId).toBe(floor1Rooms[0].id);
    }
  });

  it('synchronizes Mission Timer, Status, Emergency Level, Mission Log, Play/Pause, Scenario Switch, and Reset via StoryClock (Phase 12.2)', () => {
    const frames = generateScenarioArchive(40);
    const snapT0 = frames[0]!;
    const snapT18 = frames[18]!;
    const scenario = getScenarioById('battery-lab-fire');

    // StoryClock mission timer starts at 0 and advances deterministically
    expect(computeScenarioElapsedSeconds(scenario.chapters, 0, 0).elapsedS).toBe(0);
    const ch3Mid = computeScenarioElapsedSeconds(scenario.chapters, 3, 0.5).elapsedS;
    expect(ch3Mid).toBeGreaterThan(30);

    // Status & Emergency Level progression
    expect(deriveMissionStatus(false, 0, 0, snapT0)).toBe('STANDBY');
    expect(deriveMissionStatus(true, 3, 0.4, snapT18)).toBe('CONTAINMENT');
    expect(deriveMissionStatus(true, 9, 0.99, frames[39]!)).toBe('MISSION COMPLETE');

    expect(deriveEmergencyLevel('battery-lab-fire', 0, 0, snapT0)).toBe('GREEN');
    expect(deriveEmergencyLevel('battery-lab-fire', 1, 0.5, frames[3]!)).toBe('YELLOW');
    expect(deriveEmergencyLevel('battery-lab-fire', 3, 0.5, snapT18)).toBe('RED');
    expect(deriveEmergencyLevel('explosion', 4, 0.5, snapT18)).toBe('CRITICAL');
    expect(deriveEmergencyLevel('battery-lab-fire', 9, 0.85, frames[39]!)).toBe('GREEN');

    // Mission Log is deterministic and resets cleanly when elapsedS returns to 0
    const logInit = deriveMissionLogEntries(scenario, 0, 0, snapT0);
    expect(logInit).toHaveLength(1);
    expect(logInit[0]!.summary).toContain('Mission Initialized');

    const logActive = deriveMissionLogEntries(scenario, 4, ch3Mid, snapT18);
    expect(logActive.length).toBeGreaterThan(3);

    // Live UI Scenario Switch + Reset clears selected room & resets clock
    useScenarioDirectorStore.getState().restartScenario();
    useUiStore.setState({ selectedFloorId: 2, selectedRoomId: 201, currentTick: 12 });
    render(
      <MemoryRouter>
        <CommanderTabletPage snapshot={snapT0} />
      </MemoryRouter>
    );

    const scenarioSelect = screen.getByLabelText('Synchronized Scenario');
    fireEvent.change(scenarioSelect, { target: { value: 'chemical-leak' } });
    expect(useScenarioDirectorStore.getState().scenarioId).toBe('chemical-leak');
    expect(useUiStore.getState().currentTick).toBe(0);
    expect(useUiStore.getState().selectedRoomId).toBeNull();

    // Play/Pause synchronization updates PLAYING/PAUSED indicator
    fireEvent.click(screen.getByRole('button', { name: 'Start Simulation' }));
    expect(useScenarioDirectorStore.getState().playing).toBe(true);
    expect(screen.getByText('PLAYING')).toBeInTheDocument();

    fireEvent.click(screen.getByRole('button', { name: 'Reset Simulation' }));
    expect(useScenarioDirectorStore.getState().playing).toBe(false);
    expect(screen.getByText('PAUSED')).toBeInTheDocument();
  });

  it('supports Phase 12.10 QNX Boot sequence skip, UI audio toggle, degraded feed notice, and Alt+number keyboard navigation', () => {
    window.sessionStorage.removeItem('firevision_qnx_tablet_booted');
    useScenarioDirectorStore.getState().setScenarioId('battery-lab-fire');
    useScenarioDirectorStore.getState().setPlaying(false);

    const base = generateScenarioArchive(25)[14]!;
    const degradedSnapshot = { ...base, feedStatus: 'Degraded' as const };

    render(
      <MemoryRouter>
        <CommanderTabletPage snapshot={degradedSnapshot} />
      </MemoryRouter>
    );

    expect(screen.getByRole('status', { name: /QNX Terminal Boot Sequence/i })).toBeInTheDocument();
    fireEvent.click(screen.getByRole('button', { name: /Skip Boot/i }));
    expect(
      screen.queryByRole('status', { name: /QNX Terminal Boot Sequence/i })
    ).not.toBeInTheDocument();

    expect(
      screen.getByRole('status', { name: /Feed Synchronization Notice/i })
    ).toBeInTheDocument();

    const audioBtn = screen.getByRole('button', { name: /Toggle Optional UI Sound Effects/i });
    fireEvent.click(audioBtn);
    expect(audioBtn).toHaveAttribute('aria-pressed', 'true');

    // Alt+8 switches cleanly to Advisor module
    fireEvent.keyDown(window, { key: '8', altKey: true });
    expect(screen.getByRole('region', { name: /QNX Tactical Advisor/i })).toBeInTheDocument();
  });
});
