import { ArrowRight, Layers, X } from 'lucide-react';

interface QnxArchitectureOverlayProps {
  readonly open: boolean;
  readonly activeHopIndex: number;
  readonly onClose: () => void;
}

const ARCH_STAGES: readonly { title: string; detail: string }[] = [
  { title: 'Sensors', detail: 'Thermal, Smoke, Gas, Pressure, Door, Power, Camera AI' },
  { title: 'QNX Drivers', detail: 'Isolated hardware-level fault-protected resource managers' },
  { title: 'Microkernel', detail: 'Deterministic 1000 Hz priority scheduler & interrupt core' },
  { title: 'Services', detail: 'Isolated user-space Sensor, Building, Mission & Radio IPC' },
  { title: 'Mission Logic', detail: 'Cross-validated hazard & objective state machine' },
  { title: 'Commander Tablet', detail: 'Authoritative human tactical decision & CAD console' },
  { title: 'Digital Twin', detail: 'Synchronized 60 FPS Three.js procedural factory view' },
  { title: 'Audio', detail: 'StoryClock-synced spatial alarms, radio DSP & music' },
  { title: 'Display', detail: 'Unified multi-pane emergency command presentation' }
];

export function QnxArchitectureOverlay({
  open,
  activeHopIndex,
  onClose
}: QnxArchitectureOverlayProps) {
  if (!open) return null;

  const activeStage = activeHopIndex % ARCH_STAGES.length;

  return (
    <div
      role="dialog"
      aria-modal="true"
      aria-label="QNX System Architecture Overlay"
      className="fixed inset-0 z-50 flex items-center justify-center bg-black/80 p-4 font-mono"
    >
      <div className="w-full max-w-3xl rounded-sm border border-blue-500/70 bg-[#080b10] p-4 shadow-2xl">
        <div className="mb-3 flex items-center justify-between border-b border-[#1f2633] pb-2">
          <div className="flex items-center gap-2 text-xs font-bold uppercase tracking-wider text-blue-300">
            <Layers className="h-4 w-4 text-blue-400" aria-hidden="true" />
            QNX SDP 8.0 Deterministic End-to-End Architecture
          </div>
          <button
            type="button"
            onClick={onClose}
            aria-label="Close Architecture Overlay"
            className="rounded-sm border border-[#2b313d] bg-[#12161f] p-1 text-gray-300 hover:border-blue-400 hover:text-white"
          >
            <X className="h-3.5 w-3.5" aria-hidden="true" />
          </button>
        </div>

        <div className="flex flex-wrap items-center gap-1.5">
          {ARCH_STAGES.map((stage, idx) => (
            <div key={stage.title} className="flex items-center gap-1.5">
              <div
                className={`w-[155px] rounded-sm border p-2 transition-colors ${
                  idx === activeStage
                    ? 'border-orange-400 bg-[#1c130b] text-white'
                    : 'border-[#222833] bg-[#0c1017] text-gray-200'
                }`}
              >
                <div className="text-[10px] font-bold text-blue-300">{stage.title}</div>
                <div className="mt-0.5 text-[8px] text-gray-400">{stage.detail}</div>
              </div>
              {idx < ARCH_STAGES.length - 1 && (
                <ArrowRight className="h-3.5 w-3.5 shrink-0 text-blue-400" aria-hidden="true" />
              )}
            </div>
          ))}
        </div>
      </div>
    </div>
  );
}
