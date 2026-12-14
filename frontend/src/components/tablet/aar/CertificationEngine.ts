import type { MissionStateSnapshot } from '../mission/missionTypes';
import type { MissionScoreBreakdown } from './MissionScoringEngine';

export type CommanderRankLevel =
  | 'Recruit'
  | 'Junior Commander'
  | 'Senior Commander'
  | 'Incident Commander'
  | 'Chief Commander'
  | 'Master Commander';

export interface CommanderCertificationStatus {
  readonly currentLevel: CommanderRankLevel;
  readonly cumulativePoints: number;
  readonly nextLevel: CommanderRankLevel | null;
  readonly nextLevelThreshold: number | null;
  readonly progressToNextPct: number;
}

const RANK_TIERS: readonly { level: CommanderRankLevel; minPoints: number }[] = [
  { level: 'Recruit', minPoints: 0 },
  { level: 'Junior Commander', minPoints: 650 },
  { level: 'Senior Commander', minPoints: 1400 },
  { level: 'Incident Commander', minPoints: 2400 },
  { level: 'Chief Commander', minPoints: 3600 },
  { level: 'Master Commander', minPoints: 5000 }
];

export function evaluateCommanderCertification(
  scoring: MissionScoreBreakdown,
  missionState: MissionStateSnapshot,
  scenarioIndexOffset = 1
): CommanderCertificationStatus {
  // Deterministic cumulative score combining current incident + completed objective mastery credit
  const baseServiceCredits = Math.max(0, scenarioIndexOffset) * 1250;
  const objectiveBonus = missionState.completedObjectives.length * 45;
  const cumulativePoints = baseServiceCredits + scoring.missionScore + objectiveBonus;

  let currentIndex = 0;
  for (let i = 0; i < RANK_TIERS.length; i++) {
    if (cumulativePoints >= RANK_TIERS[i]!.minPoints) {
      currentIndex = i;
    }
  }

  const currentTier = RANK_TIERS[currentIndex]!;
  const nextTier = RANK_TIERS[currentIndex + 1] ?? null;

  const progressToNextPct = nextTier
    ? Math.max(
        5,
        Math.min(
          100,
          Math.round(
            ((cumulativePoints - currentTier.minPoints) /
              Math.max(1, nextTier.minPoints - currentTier.minPoints)) *
              100
          )
        )
      )
    : 100;

  return {
    currentLevel: currentTier.level,
    cumulativePoints,
    nextLevel: nextTier?.level ?? null,
    nextLevelThreshold: nextTier?.minPoints ?? null,
    progressToNextPct
  };
}
