import { Trophy } from 'lucide-react';
import type { MissionScoreBreakdown } from './MissionScoringEngine';
import type { CommanderGrade, PerformanceGradeResult } from './PerformanceGradeEngine';

interface MissionScoreCardProps {
  readonly scoring: MissionScoreBreakdown;
  readonly grade: PerformanceGradeResult;
}

function gradeBadgeClass(g: CommanderGrade): string {
  switch (g) {
    case 'S+':
    case 'S':
      return 'border-emerald-400 bg-emerald-950/70 text-emerald-200';
    case 'A+':
    case 'A':
      return 'border-blue-400 bg-blue-950/70 text-blue-200';
    case 'B':
    case 'C':
      return 'border-amber-400 bg-amber-950/60 text-amber-200';
    case 'D':
    case 'FAIL':
    default:
      return 'border-red-500 bg-red-950/70 text-red-200';
  }
}

export function MissionScoreCard({ scoring, grade }: MissionScoreCardProps) {
  const f = scoring.scoreFactors;
  const factors: readonly { label: string; pts: number; max: number }[] = [
    { label: 'Life Safety', pts: f.lifeSafetyComponent, max: 140 },
    { label: 'Building Protection', pts: f.buildingProtectionComponent, max: 100 },
    { label: 'Mission Time', pts: f.missionTimeComponent, max: 80 },
    { label: 'Objectives', pts: f.objectivesComponent, max: 120 },
    { label: 'Decision Accuracy', pts: f.decisionAccuracyComponent, max: 110 },
    { label: 'Response Time', pts: f.responseTimeComponent, max: 90 },
    { label: 'Resource Usage', pts: f.resourceUsageComponent, max: 80 },
    { label: 'Communication', pts: f.communicationComponent, max: 80 },
    { label: 'Risk Reduction', pts: f.riskReductionComponent, max: 100 },
    { label: 'Mission Completion', pts: f.missionCompletionComponent, max: 100 }
  ];

  return (
    <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-3 font-mono">
      <div className="flex flex-wrap items-center justify-between gap-2 border-b border-[#1f242e] pb-2">
        <div>
          <div className="flex items-center gap-1.5 text-[10px] font-bold uppercase tracking-wider text-gray-300">
            <Trophy className="h-3.5 w-3.5 text-amber-400" aria-hidden="true" />
            ICS Command Evaluation Score
          </div>
          <div className="mt-1 text-xl font-bold text-white">
            {scoring.missionScore} <span className="text-xs text-gray-400">/ 1000</span>
          </div>
        </div>

        <div className="flex items-center gap-2">
          <div
            className={`rounded-sm border px-3 py-1.5 text-center ${gradeBadgeClass(grade.grade)}`}
          >
            <div className="text-[8px] uppercase opacity-80">Grade</div>
            <div className="text-lg font-bold leading-none">{grade.grade}</div>
          </div>
        </div>
      </div>

      <div className="mt-2 text-[10px]">
        <div className="font-bold text-gray-100">{grade.title}</div>
        <div className="text-[9px] text-gray-400">{grade.summary}</div>
      </div>

      <div className="mt-2.5 grid grid-cols-2 gap-1.5 text-[9px] sm:grid-cols-5">
        {factors.map((item) => (
          <div
            key={item.label}
            className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1"
          >
            <div className="truncate text-[8px] text-gray-400">{item.label}</div>
            <div className="font-bold text-gray-100">
              {item.pts} <span className="text-[8px] text-gray-500">/ {item.max}</span>
            </div>
          </div>
        ))}
      </div>
    </section>
  );
}
