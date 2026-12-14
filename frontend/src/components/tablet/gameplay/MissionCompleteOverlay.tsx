import { motion } from 'framer-motion';
import { Award, BarChart3, CheckCircle2, FileText, RotateCcw } from 'lucide-react';
import type { TabletCenterModule } from '../TabletCommandDock';
import type { AfterActionReviewSnapshot } from '../aar/MissionReportEngine';

interface MissionCompleteOverlayProps {
  readonly scenarioTitle: string;
  readonly aar: AfterActionReviewSnapshot;
  readonly onOpenModule: (mod: TabletCenterModule) => void;
  readonly onReplayMission: () => void;
  readonly onDismiss: () => void;
}

export function MissionCompleteOverlay({
  scenarioTitle,
  aar,
  onOpenModule,
  onReplayMission,
  onDismiss
}: MissionCompleteOverlayProps) {
  return (
    <motion.section
      initial={{ opacity: 0, scale: 0.98 }}
      animate={{ opacity: 1, scale: 1 }}
      transition={{ duration: 0.18, ease: 'easeOut' }}
      aria-label="Mission Complete Summary Overlay"
      className="flex h-full min-h-0 flex-col justify-between overflow-y-auto bg-[#0b1014] p-4 font-mono"
    >
      <div className="space-y-3">
        <div className="flex flex-wrap items-center justify-between gap-2 border-b border-emerald-700/60 pb-2.5">
          <div>
            <div className="flex items-center gap-1.5 text-[10px] font-bold uppercase tracking-wider text-emerald-300">
              <CheckCircle2 className="h-4 w-4 text-emerald-400" aria-hidden="true" />
              MISSION COMPLETE • SIMULATION FROZEN
            </div>
            <h2 className="mt-1 text-base font-bold text-white">{scenarioTitle}</h2>
          </div>

          <div className="rounded-sm border border-emerald-500 bg-emerald-950/70 px-3 py-1.5 text-center">
            <div className="text-[8px] uppercase text-emerald-300">ICS Grade</div>
            <div className="text-lg font-bold text-white">
              {aar.grade.grade} ({aar.scoring.missionScore}/1000)
            </div>
          </div>
        </div>

        <div className="rounded-sm border border-[#222833] bg-[#10131a] p-2.5 text-[10px] text-gray-200">
          <div className="font-bold text-white">{aar.grade.title}</div>
          <p className="mt-0.5 text-[9px] text-gray-400">{aar.grade.summary}</p>
          <div className="mt-2 text-[9px] text-blue-300">
            Commander Certification: <strong>{aar.certification.currentLevel}</strong> •{' '}
            {aar.badges.filter((b) => b.unlocked).length} Badges Unlocked
          </div>
        </div>

        <div className="grid grid-cols-1 gap-2 sm:grid-cols-2">
          <button
            type="button"
            onClick={() => onOpenModule('aar')}
            className="inline-flex items-center justify-center gap-2 rounded-sm border border-emerald-500 bg-emerald-600 px-3 py-2 text-[10px] font-bold uppercase text-black hover:bg-emerald-500"
          >
            <Award className="h-4 w-4" aria-hidden="true" />
            After Action Review
          </button>
          <button
            type="button"
            onClick={() => onOpenModule('report')}
            className="inline-flex items-center justify-center gap-2 rounded-sm border border-blue-500 bg-[#162238] px-3 py-2 text-[10px] font-bold uppercase text-white hover:bg-[#1c2c48]"
          >
            <FileText className="h-4 w-4" aria-hidden="true" />
            Mission Report
          </button>
          <button
            type="button"
            onClick={() => onOpenModule('analytics')}
            className="inline-flex items-center justify-center gap-2 rounded-sm border border-[#2b313d] bg-[#141821] px-3 py-2 text-[10px] font-bold uppercase text-gray-100 hover:border-blue-500"
          >
            <BarChart3 className="h-4 w-4" aria-hidden="true" />
            Analytics & Consequences
          </button>
          <button
            type="button"
            onClick={onReplayMission}
            className="inline-flex items-center justify-center gap-2 rounded-sm border border-[#2b313d] bg-[#141821] px-3 py-2 text-[10px] font-bold uppercase text-gray-100 hover:border-amber-500"
          >
            <RotateCcw className="h-4 w-4" aria-hidden="true" />
            Replay Mission
          </button>
        </div>
      </div>

      <div className="mt-3 flex justify-end border-t border-[#222833] pt-2">
        <button
          type="button"
          onClick={onDismiss}
          className="text-[9px] text-gray-400 underline hover:text-gray-200"
        >
          Return to Tactical Map
        </button>
      </div>
    </motion.section>
  );
}
