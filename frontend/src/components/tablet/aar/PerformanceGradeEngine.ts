import type { MissionScoreBreakdown } from './MissionScoringEngine';

export type CommanderGrade = 'S+' | 'S' | 'A+' | 'A' | 'B' | 'C' | 'D' | 'FAIL';

export interface PerformanceGradeResult {
  readonly grade: CommanderGrade;
  readonly title: string;
  readonly summary: string;
  readonly passed: boolean;
}

export function evaluateCommanderGrade(
  scoring: MissionScoreBreakdown,
  failureCount: number
): PerformanceGradeResult {
  const score = scoring.missionScore;
  const lifeSafety = scoring.categoryScores.lifeSafety;

  if (lifeSafety < 35 || failureCount >= 3 || score < 380) {
    return {
      grade: 'FAIL',
      title: 'Unsatisfactory Command Execution',
      summary: 'Critical safety thresholds breached or excessive unmitigated objective failures.',
      passed: false
    };
  }
  if (score >= 940 && failureCount === 0 && lifeSafety >= 90) {
    return {
      grade: 'S+',
      title: 'Exemplary Strategic Command',
      summary: 'Zero failures with peak life-safety protection and instantaneous QNX coordination.',
      passed: true
    };
  }
  if (score >= 890 && failureCount === 0) {
    return {
      grade: 'S',
      title: 'Superior Incident Command',
      summary: 'Highly disciplined containment, evacuation, and multi-team tasking.',
      passed: true
    };
  }
  if (score >= 830 && failureCount <= 1) {
    return {
      grade: 'A+',
      title: 'Distinguished Tactical Command',
      summary: 'Prompt decision accuracy with strong asset conservation.',
      passed: true
    };
  }
  if (score >= 760) {
    return {
      grade: 'A',
      title: 'Proficient Incident Command',
      summary: 'Effective emergency control across critical mission phases.',
      passed: true
    };
  }
  if (score >= 660) {
    return {
      grade: 'B',
      title: 'Competent Operations Command',
      summary: 'Core objectives met with minor response timing margins for improvement.',
      passed: true
    };
  }
  if (score >= 540) {
    return {
      grade: 'C',
      title: 'Satisfactory Baseline Command',
      summary: 'Incident stabilized, though delays expanded hazard exposure windows.',
      passed: true
    };
  }
  return {
    grade: 'D',
    title: 'Marginal Tactical Control',
    summary: 'Heavy resource strain and delayed checkpoint confirmations detected.',
    passed: true
  };
}
