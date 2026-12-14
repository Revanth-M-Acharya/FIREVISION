import { fireEvent, render, screen } from '@testing-library/react';
import { describe, expect, it, vi } from 'vitest';
import {
  BOOT_STATUS_CARDS,
  BOOT_TERMINAL_LINES,
  BOOT_TOTAL_DURATION_MS,
  evaluateBootTimeline
} from '../src/components/tablet/boot/BootAnimationController';
import { QnxBootSequence } from '../src/components/tablet/boot/QnxBootSequence';
import { QnxBootOverlay } from '../src/components/tablet/QnxBootOverlay';

const SAMPLE_PACKAGE = {
  missionName: 'Fire in Battery Lab',
  threatLevel: 'HIGH',
  incidentType: 'Thermal Runaway',
  weather: '18°C • Clear • Wind 8 km/h NW',
  initialResponders: 14,
  buildingOccupancy: 24,
  durationEstimate: '02:30',
  primaryObjectives: ['Confirm incident', 'Isolate power'],
  secondaryObjectives: ['Evacuate East Wing']
};

describe('Phase 13.2A — Cinematic QNX Boot Experience', () => {
  it('evaluates deterministic boot stages 1 through 7 and completion across 9.6s timeline', () => {
    expect(evaluateBootTimeline(0).stage).toBe(1);
    expect(evaluateBootTimeline(600).showStage1Header).toBe(true);
    expect(evaluateBootTimeline(2000).stage).toBe(2);
    expect(evaluateBootTimeline(2000).terminalLinesVisible).toBeGreaterThan(0);
    expect(evaluateBootTimeline(3600).stage).toBe(3);
    expect(evaluateBootTimeline(4900).stage).toBe(4);
    expect(evaluateBootTimeline(6400).stage).toBe(5);
    expect(evaluateBootTimeline(7800).stage).toBe(6);
    expect(evaluateBootTimeline(7800).authGranted).toBe(true);
    expect(evaluateBootTimeline(8800).stage).toBe(7);
    expect(evaluateBootTimeline(BOOT_TOTAL_DURATION_MS).completed).toBe(true);
  });

  it('renders stages 3-7 cleanly via QnxBootSequence', () => {
    const { rerender } = render(
      <QnxBootSequence
        timeline={evaluateBootTimeline(3500)}
        commanderName="Revanth Acharya"
        missionPackage={SAMPLE_PACKAGE}
        onSkip={() => {}}
      />
    );
    expect(screen.getByText(/TACTICAL INCIDENT COMMAND SIMULATOR/i)).toBeInTheDocument();

    rerender(
      <QnxBootSequence
        timeline={evaluateBootTimeline(5000)}
        commanderName="Revanth Acharya"
        missionPackage={SAMPLE_PACKAGE}
        onSkip={() => {}}
      />
    );
    expect(screen.getByLabelText(/QNX Subsystem Load Progress/i)).toBeInTheDocument();

    rerender(
      <QnxBootSequence
        timeline={evaluateBootTimeline(6900)}
        commanderName="Revanth Acharya"
        missionPackage={SAMPLE_PACKAGE}
        onSkip={() => {}}
      />
    );
    expect(screen.getByText(BOOT_STATUS_CARDS[0]!.system)).toBeInTheDocument();

    rerender(
      <QnxBootSequence
        timeline={evaluateBootTimeline(7800)}
        commanderName="Revanth Acharya"
        missionPackage={SAMPLE_PACKAGE}
        onSkip={() => {}}
      />
    );
    expect(screen.getByText('ACCESS GRANTED')).toBeInTheDocument();

    rerender(
      <QnxBootSequence
        timeline={evaluateBootTimeline(8600)}
        commanderName="Revanth Acharya"
        missionPackage={SAMPLE_PACKAGE}
        onSkip={() => {}}
      />
    );
    expect(screen.getByText(/MISSION PACKAGE RECEIVED/i)).toBeInTheDocument();
    expect(BOOT_TERMINAL_LINES.length).toBeGreaterThanOrEqual(10);
  });

  it('skips on Escape or Space and suppresses replay within the same browser session', () => {
    window.sessionStorage.removeItem('firevision_qnx_tablet_booted');
    const onComplete = vi.fn();

    const { unmount } = render(<QnxBootOverlay onComplete={onComplete} />);
    expect(screen.getByRole('status', { name: /QNX Terminal Boot Sequence/i })).toBeInTheDocument();

    fireEvent.keyDown(window, { key: 'Escape' });
    expect(
      screen.queryByRole('status', { name: /QNX Terminal Boot Sequence/i })
    ).not.toBeInTheDocument();
    expect(onComplete).toHaveBeenCalledTimes(1);
    expect(window.sessionStorage.getItem('firevision_qnx_tablet_booted')).toBe('1');
    unmount();

    // Re-mounting during same session must skip automatically
    render(<QnxBootOverlay onComplete={onComplete} />);
    expect(
      screen.queryByRole('status', { name: /QNX Terminal Boot Sequence/i })
    ).not.toBeInTheDocument();
  });
});
