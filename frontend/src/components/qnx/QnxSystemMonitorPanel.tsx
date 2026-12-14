import { useMemo, useState } from 'react';
import { Cpu, Layers } from 'lucide-react';
import type { ScenarioDefinition } from '../../director/ScenarioCatalog';
import type { QnxOrchestrationState } from '../../simulation/QnxOrchestrationEngine';
import type { DigitalTwinSnapshot } from '../../types/snapshot';
import { evaluateQnxCpuAndMetrics } from './QnxCpuMonitor';
import { evaluateQnxFaultIsolation } from './QnxFaultIsolationEngine';
import { QnxFaultIsolationPanel } from './QnxFaultIsolationPanel';
import { evaluateQnxHealthMonitor } from './QnxHealthMonitor';
import { evaluateQnxMessageFlow } from './QnxMessageFlowEngine';
import { QnxMessageFlowPanel } from './QnxMessageFlowPanel';
import { QnxProcessPanel } from './QnxProcessPanel';
import { evaluateQnxProcesses } from './QnxProcessVisualizer';
import { QnxRealtimeMetrics } from './QnxRealtimeMetrics';
import { evaluateQnxScheduler } from './QnxSchedulerEngine';
import { QnxSchedulerPanel } from './QnxSchedulerPanel';
import { buildQnxSensorTimeline } from './QnxSensorTimeline';
import { QnxSensorTimelinePanel } from './QnxSensorTimelinePanel';

interface QnxSystemMonitorPanelProps {
  readonly qnx: QnxOrchestrationState;
  readonly scenario: ScenarioDefinition;
  readonly chapterIndex: number;
  readonly missionElapsedS: number;
  readonly snapshot: DigitalTwinSnapshot;
  readonly activeCheckpointPresent: boolean;
  readonly fps: number;
  readonly synchronized: boolean;
  readonly onHighlightRoom?: (roomId: number | null, floorId: number) => void;
  readonly onOpenArchitectureOverlay?: () => void;
}

type QnxMonitorTab = 'scheduler' | 'ipc' | 'sensors' | 'metrics';

export function QnxSystemMonitorPanel({
  qnx,
  scenario,
  chapterIndex,
  missionElapsedS,
  snapshot,
  activeCheckpointPresent,
  fps,
  synchronized,
  onHighlightRoom,
  onOpenArchitectureOverlay
}: QnxSystemMonitorPanelProps) {
  const [activeTab, setActiveTab] = useState<QnxMonitorTab>('scheduler');

  const scheduler = useMemo(
    () => evaluateQnxScheduler(qnx, chapterIndex, missionElapsedS, activeCheckpointPresent),
    [qnx, chapterIndex, missionElapsedS, activeCheckpointPresent]
  );

  const processes = useMemo(
    () => evaluateQnxProcesses(chapterIndex, missionElapsedS, snapshot, activeCheckpointPresent),
    [chapterIndex, missionElapsedS, snapshot, activeCheckpointPresent]
  );

  const messageFlow = useMemo(
    () => evaluateQnxMessageFlow(missionElapsedS, snapshot.tick),
    [missionElapsedS, snapshot.tick]
  );

  const health = useMemo(
    () => evaluateQnxHealthMonitor(qnx, snapshot, chapterIndex, missionElapsedS),
    [qnx, snapshot, chapterIndex, missionElapsedS]
  );

  const faultIsolation = useMemo(
    () => evaluateQnxFaultIsolation(snapshot, chapterIndex),
    [snapshot, chapterIndex]
  );

  const sensorTimeline = useMemo(
    () => buildQnxSensorTimeline(scenario, chapterIndex, missionElapsedS, snapshot),
    [scenario, chapterIndex, missionElapsedS, snapshot]
  );

  const cpuMetrics = useMemo(
    () => evaluateQnxCpuAndMetrics(qnx, snapshot.tick, fps, synchronized),
    [qnx, snapshot.tick, fps, synchronized]
  );

  return (
    <section
      aria-label="QNX RTOS System Monitor"
      className="flex h-full min-h-0 flex-col bg-[#090c11]"
    >
      {/* Header */}
      <div className="flex flex-wrap items-center justify-between gap-2 border-b border-[#2b313d] bg-[#0e131b] px-3 py-1.5 font-mono">
        <div className="flex items-center gap-1.5 text-[10px] font-bold uppercase tracking-wider text-blue-300">
          <Cpu className="h-3.5 w-3.5 text-blue-400" aria-hidden="true" />
          QNX SDP 8.0 RTOS Showcase
        </div>

        <div className="flex flex-wrap items-center gap-1 text-[9px]">
          {(
            [
              ['scheduler', 'Scheduler & Procs'],
              ['ipc', 'Microkernel & IPC'],
              ['sensors', 'Sensors & Faults'],
              ['metrics', 'Metrics']
            ] as const
          ).map(([id, label]) => (
            <button
              key={id}
              type="button"
              onClick={() => setActiveTab(id)}
              aria-pressed={activeTab === id}
              className={`rounded-sm border px-2 py-0.5 uppercase ${
                activeTab === id
                  ? 'border-blue-500 bg-[#182235] font-bold text-white'
                  : 'border-[#2b313d] bg-[#090c10] text-gray-300 hover:border-blue-500/60'
              }`}
            >
              {label}
            </button>
          ))}
          {onOpenArchitectureOverlay && (
            <button
              type="button"
              onClick={onOpenArchitectureOverlay}
              className="inline-flex items-center gap-1 rounded-sm border border-orange-500/70 bg-[#1e140c] px-2 py-0.5 text-[9px] font-bold uppercase text-orange-200 hover:bg-[#2b1c10]"
            >
              <Layers className="h-3 w-3" aria-hidden="true" />
              Architecture
            </button>
          )}
        </div>
      </div>

      {/* Body */}
      <div className="min-h-0 flex-1 space-y-2.5 overflow-y-auto p-2.5">
        {activeTab === 'scheduler' && (
          <>
            <QnxSchedulerPanel scheduler={scheduler} />
            <QnxProcessPanel processes={processes} cpu={cpuMetrics} />
          </>
        )}

        {activeTab === 'ipc' && <QnxMessageFlowPanel messageFlow={messageFlow} />}

        {activeTab === 'sensors' && (
          <>
            <QnxSensorTimelinePanel events={sensorTimeline} onHighlightRoom={onHighlightRoom} />
            <QnxFaultIsolationPanel health={health} faultIsolation={faultIsolation} />
          </>
        )}

        {activeTab === 'metrics' && <QnxRealtimeMetrics metrics={cpuMetrics} />}
      </div>
    </section>
  );
}
