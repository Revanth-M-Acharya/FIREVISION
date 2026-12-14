import { Shield } from 'lucide-react';
import { BOOT_TERMINAL_LINES, type BootTimelineSnapshot } from './BootAnimationController';
import { BootProgress } from './BootProgress';
import { CommanderAuthentication } from './CommanderAuthentication';
import { type BootMissionPackageInfo, MissionPackageCard } from './MissionPackageCard';
import { SystemStatusGrid } from './SystemStatusGrid';

interface QnxBootSequenceProps {
  readonly timeline: BootTimelineSnapshot;
  readonly commanderName: string;
  readonly missionPackage: BootMissionPackageInfo;
  readonly onSkip: () => void;
}

export function QnxBootSequence({
  timeline,
  commanderName,
  missionPackage,
  onSkip
}: QnxBootSequenceProps) {
  const { stage } = timeline;

  return (
    <div
      role="status"
      aria-live="polite"
      aria-label="QNX Terminal Boot Sequence"
      className="pointer-events-none fixed inset-0 z-40 flex items-center justify-center bg-black/80 p-4 backdrop-blur-[2px]"
    >
      <div className="pointer-events-auto relative w-full max-w-2xl overflow-hidden rounded-sm border border-[#2b313d] bg-[#05070a] p-5 font-mono shadow-2xl">
        {/* Top Control Bar */}
        <div className="mb-3 flex items-center justify-between border-b border-[#19202b] pb-2 text-[9px] text-gray-400">
          <div className="flex items-center gap-2">
            <span className="h-2 w-2 rounded-full bg-emerald-400" aria-hidden="true" />
            <span>QNX SDP 8.0 • STAGE {stage}/7 • TACTICAL BOOT</span>
          </div>
          <button
            type="button"
            onClick={onSkip}
            className="rounded-sm border border-[#2b313d] bg-[#12161f] px-2.5 py-0.5 text-[9px] font-bold text-gray-200 hover:border-blue-500 hover:text-white focus-visible:outline focus-visible:outline-2 focus-visible:outline-blue-400"
          >
            Skip Boot (ESC / Space)
          </button>
        </div>

        {/* Stage 1: Black Terminal + Blinking Cursor */}
        {stage === 1 && (
          <div className="flex min-h-[240px] flex-col justify-center px-2 text-emerald-400">
            {!timeline.showStage1Header ? (
              <span className="inline-block h-4 w-2 animate-pulse bg-emerald-400" />
            ) : (
              <div className="space-y-1">
                <div className="text-lg font-bold tracking-widest text-white">
                  PROJECT FIREVISION
                </div>
                <div className="text-xs text-emerald-400">
                  Powered by QNX SDP 8.0{' '}
                  <span className="inline-block h-3 w-1.5 animate-pulse bg-emerald-400 align-middle" />
                </div>
              </div>
            )}
          </div>
        )}

        {/* Stage 2: Animated Terminal Output */}
        {stage === 2 && (
          <div className="min-h-[240px] space-y-1 overflow-y-auto px-1 text-[11px] text-emerald-400">
            {BOOT_TERMINAL_LINES.slice(0, timeline.terminalLinesVisible).map((line) => (
              <div key={line} className="flex items-center justify-between">
                <span>&gt; {line}</span>
                {line.endsWith('OK') && <span className="text-[9px] text-emerald-300">[OK]</span>}
              </div>
            ))}
            <span className="inline-block h-3.5 w-2 animate-pulse bg-emerald-400" />
          </div>
        )}

        {/* Stage 3: FIREVISION Logo Splash */}
        {stage === 3 && (
          <div className="relative flex min-h-[240px] flex-col items-center justify-center overflow-hidden rounded-sm border border-[#1a2230] bg-[radial-gradient(circle_at_center,_#122038_0%,_#05070a_75%)] text-center">
            <Shield className="mb-2 h-10 w-10 text-red-500" aria-hidden="true" />
            <div className="text-2xl font-bold tracking-[0.25em] text-white">FIREVISION</div>
            <div className="mt-1.5 text-[10px] tracking-[0.2em] text-blue-300">
              TACTICAL INCIDENT COMMAND SIMULATOR
            </div>
          </div>
        )}

        {/* Stage 4: Independent Loading Bars */}
        {stage === 4 && (
          <div className="min-h-[240px]">
            <BootProgress percentages={timeline.loadingBarsPct} />
          </div>
        )}

        {/* Stage 5: System Status Cards */}
        {stage === 5 && (
          <div className="min-h-[240px]">
            <SystemStatusGrid visibleCount={timeline.statusCardsVisible} />
          </div>
        )}

        {/* Stage 6: Commander Authentication */}
        {stage === 6 && (
          <div className="flex min-h-[240px] items-center justify-center">
            <CommanderAuthentication
              commanderName={commanderName}
              scenarioTitle={missionPackage.missionName}
              missionType={missionPackage.incidentType}
              granted={timeline.authGranted}
            />
          </div>
        )}

        {/* Stage 7: Mission Package Received */}
        {stage === 7 && (
          <div className="min-h-[240px]">
            <MissionPackageCard pkg={missionPackage} />
          </div>
        )}
      </div>
    </div>
  );
}
