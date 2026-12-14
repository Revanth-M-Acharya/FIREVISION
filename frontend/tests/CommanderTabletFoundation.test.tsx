import { fireEvent, render, screen } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { describe, expect, it } from 'vitest';
import { buildTabletTacticalData } from '../src/components/tablet/buildTabletTacticalData';
import type { TacticalEntityKind } from '../src/components/tablet/tabletTypes';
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
      'Robot',
      'Firefighter',
      'Civilian',
      'Police',
      'EMS',
      'Drone',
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
    expect(
      screen.getByLabelText('Commander Tablet Modules (Placeholder Dock)')
    ).toBeInTheDocument();
    expect(
      screen.getByRole('status', { name: 'Commander Tablet Synchronization Status Bar' })
    ).toBeInTheDocument();

    // Commander header details
    expect(screen.getByText('PROJECT FIREVISION')).toBeInTheDocument();
    expect(screen.getByText('QNX Neutrino RTOS')).toBeInTheDocument();
    expect(screen.getByText('Revanth Acharya')).toBeInTheDocument();

    // Placeholder bottom dock buttons are disabled / non-mutating
    for (const label of [
      'Teams',
      'Robots',
      'Objectives',
      'Events',
      'Communications',
      'Medical',
      'Logs',
      'Settings',
      'Map',
      'Resources'
    ]) {
      const btn = screen.getByRole('button', { name: label });
      expect(btn).toBeDisabled();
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
});
