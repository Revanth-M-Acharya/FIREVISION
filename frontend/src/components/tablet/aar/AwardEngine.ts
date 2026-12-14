import type { CommanderAnalyticsSnapshot } from '../analytics/ConsequenceEngine';
import type { IssuedCommandRecord } from '../decisions/decisionTypes';
import type { MissionScoreBreakdown } from './MissionScoringEngine';
import type { PerformanceGradeResult } from './PerformanceGradeEngine';

export interface MissionBadgeItem {
  readonly id: string;
  readonly title: string;
  readonly criteria: string;
  readonly unlocked: boolean;
}

export function evaluateMissionAwards(
  scoring: MissionScoreBreakdown,
  grade: PerformanceGradeResult,
  analytics: CommanderAnalyticsSnapshot,
  issuedCommands: readonly IssuedCommandRecord[]
): readonly MissionBadgeItem[] {
  const c = scoring.categoryScores;
  const hazmatCmds = issuedCommands.filter(
    (cmd) => cmd.team === 'HAZMAT TEAM' || cmd.command === 'Request HazMat'
  ).length;

  return [
    {
      id: 'badge-perfect-evac',
      title: 'Perfect Evacuation',
      criteria: 'Achieve >= 90% evacuation clearance score.',
      unlocked: c.evacuation >= 90
    },
    {
      id: 'badge-zero-casualties',
      title: 'Zero Casualties',
      criteria: 'Maintain >= 85% life safety with zero mission failures.',
      unlocked: c.lifeSafety >= 85 && analytics.outcome.failureCount === 0
    },
    {
      id: 'badge-rapid-response',
      title: 'Rapid Response',
      criteria: 'Achieve >= 88% decision timing accuracy.',
      unlocked: c.decisionTiming >= 88
    },
    {
      id: 'badge-excellent-commander',
      title: 'Excellent Commander',
      criteria: 'Earn Commander Grade A or higher.',
      unlocked: ['S+', 'S', 'A+', 'A'].includes(grade.grade)
    },
    {
      id: 'badge-hazmat-expert',
      title: 'HazMat Expert',
      criteria: 'Coordinate HazMat containment cleanly with >= 75% hazard control.',
      unlocked: (hazmatCmds > 0 || c.hazardContainment >= 82) && c.hazardContainment >= 75
    },
    {
      id: 'badge-containment-master',
      title: 'Containment Master',
      criteria: 'Reach >= 85% hazard containment score.',
      unlocked: c.hazardContainment >= 85
    },
    {
      id: 'badge-comm-expert',
      title: 'Communication Expert',
      criteria: 'Maintain >= 90% multi-team radio network clarity.',
      unlocked: c.communication >= 90
    },
    {
      id: 'badge-decision-master',
      title: 'Decision Master',
      criteria: 'Zero expired checkpoints and >= 85% tactical accuracy.',
      unlocked:
        analytics.commandQuality.expiredDecisionsCount === 0 &&
        analytics.commandQuality.decisionAccuracyPct >= 85
    },
    {
      id: 'badge-gold-mission',
      title: 'Gold Mission',
      criteria: 'Achieve Mission Score >= 850 / 1000.',
      unlocked: scoring.missionScore >= 850
    },
    {
      id: 'badge-silver-mission',
      title: 'Silver Mission',
      criteria: 'Achieve Mission Score >= 720 / 1000.',
      unlocked: scoring.missionScore >= 720
    },
    {
      id: 'badge-bronze-mission',
      title: 'Bronze Mission',
      criteria: 'Complete mission with passing score >= 580 / 1000.',
      unlocked: scoring.missionScore >= 580
    }
  ];
}
