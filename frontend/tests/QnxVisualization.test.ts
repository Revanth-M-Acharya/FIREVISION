import React from 'react';
import { fireEvent, render, screen } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { describe, expect, it, vi } from 'vitest';
import { QnxArchitectureOverlay } from '../src/components/qnx/QnxArchitectureOverlay';
import { evaluateQnxCpuAndMetrics } from '../src/components/qnx/QnxCpuMonitor';
import { evaluateQnxFaultIsolation } from '../src/components/qnx/QnxFaultIsolationEngine';
import { evaluateQnxHealthMonitor } from '../src/components/qnx/QnxHealthMonitor';
import { evaluateQnxMessageFlow } from '../src/components/qnx/QnxMessageFlowEngine';
import { evaluateQnxProcesses } from '../src/components/qnx/QnxProcessVisualizer';
import { evaluateQnxScheduler } from '../src/components/qnx/QnxSchedulerEngine';
import { buildQnxSensorTimeline } from '../src/components/qnx/QnxSensorTimeline';
import { QnxSystemMonitorPanel } from '../src/components/qnx/QnxSystemMonitorPanel';
import { getScenarioById } from '../src/director/ScenarioCatalog';
import CommanderTabletPage from '../src/pages/CommanderTabletPage';
import { generateScenarioArchive } from '../src/services/MockSnapshotProvider';
import { computeQnxOrchestrationState } from '../src/simulation/QnxOrchestrationEngine';

describe('Phase 13.5 — QNX Real-Time Operating System Showcase', () => {
  it('evaluates QNX scheduler, priorities, processes, IPC message flow, health, fault isolation, sensor timeline, and CPU metrics deterministically', () => {
    const snapshot = generateScenarioArchive(25)[16]!;
    const scenario = getScenarioById('battery-lab-fire');
    const qnx = computeQnxOrchestrationState(snapshot);

    const sched = evaluateQnxScheduler(qnx, 4, 48, true);
    expect(sched.schedulingFreqHz).toBe(1000);
    expect(sched.dispatcherPreemption).toBe(true);
    expect(sched.priorityState.bands.map((b) => b.priority)).toEqual([255, 200, 180, 120, 50]);

    const procs = evaluateQnxProcesses(4, 48, snapshot, true);
    expect(procs).toHaveLength(7);
    expect(procs.some((p) => p.serviceName === 'Mission Service')).toBe(true);

    const ipc = evaluateQnxMessageFlow(48, snapshot.tick);
    expect(ipc.hops).toHaveLength(9);
    expect(ipc.microkernelBlocks).toHaveLength(8);
    expect(ipc.hops.some((h) => h.verb === 'SEND')).toBe(true);
    expect(ipc.hops.some((h) => h.verb === 'RECEIVE')).toBe(true);
    expect(ipc.hops.some((h) => h.verb === 'REPLY')).toBe(true);

    const health = evaluateQnxHealthMonitor(qnx, snapshot, 4, 48);
    expect(['green', 'yellow', 'red']).toContain(health.overallColor);
    expect(health.watchdogStatus).toContain('ARMED');

    const fault = evaluateQnxFaultIsolation(snapshot, 7);
    expect(fault.stages.map((s) => s.stage)).toEqual([
      'Component Failure',
      'Isolation',
      'Fallback',
      'Recovery',
      'Healthy'
    ]);

    const timeline = buildQnxSensorTimeline(scenario, 5, 60, snapshot);
    expect(timeline.length).toBe(7);
    expect(timeline.some((t) => t.sensorType === 'Camera AI')).toBe(true);

    const cpu = evaluateQnxCpuAndMetrics(qnx, snapshot.tick, 60, true);
    expect(cpu.targetFps).toBe(60);
    expect(cpu.synchronizationState).toBe('LOCKED 1:1');
  });

  it('renders QnxSystemMonitorPanel tabs, highlights room on sensor event click, and renders QnxArchitectureOverlay', () => {
    const snapshot = generateScenarioArchive(25)[16]!;
    const scenario = getScenarioById('battery-lab-fire');
    const qnx = computeQnxOrchestrationState(snapshot);
    const onHighlightRoom = vi.fn();

    render(
      React.createElement(QnxSystemMonitorPanel, {
        qnx,
        scenario,
        chapterIndex: 5,
        missionElapsedS: 60,
        snapshot,
        activeCheckpointPresent: true,
        fps: 60,
        synchronized: true,
        onHighlightRoom
      })
    );

    expect(screen.getByRole('region', { name: /QNX RTOS System Monitor/i })).toBeInTheDocument();
    expect(screen.getByRole('region', { name: /QNX Real-Time Scheduler/i })).toBeInTheDocument();

    fireEvent.click(screen.getByRole('button', { name: /Microkernel & IPC/i }));
    expect(screen.getByRole('region', { name: /QNX IPC Message Passing/i })).toBeInTheDocument();

    fireEvent.click(screen.getByRole('button', { name: /Sensors & Faults/i }));
    expect(
      screen.getByRole('region', { name: /QNX Fault Isolation Pipeline/i })
    ).toBeInTheDocument();
    fireEvent.click(screen.getByText('Temperature').closest('button')!);
    expect(onHighlightRoom).toHaveBeenCalledTimes(1);

    fireEvent.click(screen.getByRole('button', { name: /Metrics/i }));
    expect(
      screen.getByRole('region', { name: /QNX Real-Time Performance Metrics/i })
    ).toBeInTheDocument();

    render(
      React.createElement(QnxArchitectureOverlay, {
        open: true,
        activeHopIndex: 2,
        onClose: () => {}
      })
    );
    expect(
      screen.getByRole('dialog', { name: /QNX System Architecture Overlay/i })
    ).toBeInTheDocument();
  });

  it('opens QNX RTOS Showcase and Architecture Overlay directly from CommanderTabletPage bezel', () => {
    window.sessionStorage.setItem('firevision_qnx_tablet_booted', '1');
    const snapshot = generateScenarioArchive(25)[14]!;

    render(
      React.createElement(
        MemoryRouter,
        null,
        React.createElement(CommanderTabletPage, { snapshot })
      )
    );

    fireEvent.click(screen.getByRole('button', { name: /Toggle QNX RTOS Showcase/i }));
    expect(screen.getByRole('region', { name: /QNX RTOS System Monitor/i })).toBeInTheDocument();

    fireEvent.click(screen.getByRole('button', { name: /Open QNX Architecture Overlay/i }));
    expect(
      screen.getByRole('dialog', { name: /QNX System Architecture Overlay/i })
    ).toBeInTheDocument();
  });
});
