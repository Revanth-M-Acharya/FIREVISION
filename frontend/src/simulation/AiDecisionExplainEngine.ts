import type { DigitalTwinSnapshot } from '../types/snapshot';

export interface AiRouteAlternative {
  readonly label: string;
  readonly riskPct: number;
  readonly etaS: number;
  readonly selected: boolean;
}

export interface AiDecisionTrace {
  readonly id: string;
  readonly triggerTick: number;
  readonly title: string;
  readonly triggerReason: string;
  readonly confidencePct: number;
  readonly timeSavingsS: number;
  readonly riskScorePct: number;
  readonly riskReductionPct: number;
  readonly etaS: number;
  readonly impact: string;
  readonly unitsRedirected: readonly string[];
  readonly alternatives: readonly AiRouteAlternative[];
}

const TRACE_CATALOG: readonly AiDecisionTrace[] = [
  {
    id: 'ai-trace-10',
    triggerTick: 10,
    title: 'Lab 201 North Portal Blocked → Stair-B Route Selected',
    triggerReason:
      'Route #4 exceeded 85% thermal threshold; A* generated pressurized Stair-B bypass.',
    confidencePct: 96,
    timeSavingsS: 38,
    riskScorePct: 18,
    riskReductionPct: 76,
    etaS: 54,
    impact: 'Preserves safe interior rescue corridor for Occupant-01 extraction',
    unitsRedirected: ['E1-RESCUE', 'E1-LEAD'],
    alternatives: [
      { label: 'North Portal (Blocked)', riskPct: 94, etaS: 92, selected: false },
      { label: 'Pressurized Stair-B Spine', riskPct: 18, etaS: 54, selected: true }
    ]
  },
  {
    id: 'ai-trace-18',
    triggerTick: 18,
    title: 'Zone-1 Damper Isolation & Roof Exhaust Rebalance',
    triggerReason:
      'Vertical smoke migration detected on Level 2; isolation minimizes stairwell exposure.',
    confidencePct: 91,
    timeSavingsS: 24,
    riskScorePct: 26,
    riskReductionPct: 34,
    etaS: 12,
    impact: 'Maintains +35 Pa Stair-B clean airlock for egress & rescue',
    unitsRedirected: ['HVAC-M', 'L2-VENT'],
    alternatives: [
      { label: 'Passive Louvers Only', riskPct: 60, etaS: 36, selected: false },
      { label: 'Seal Zone-1 + 48.5k CFM Exhaust', riskPct: 26, etaS: 12, selected: true }
    ]
  },
  {
    id: 'ai-trace-26',
    triggerTick: 26,
    title: 'GAS-201 Fault Bypass → RECON-BOT-01 Threshold Hold',
    triggerReason:
      'GAS-201 confidence dropped to 72%; planner shifted IR scout to stand-off monitoring.',
    confidencePct: 89,
    timeSavingsS: 15,
    riskScorePct: 22,
    riskReductionPct: 42,
    etaS: 19,
    impact: 'Eliminates blind-entry risk while retaining continuous thermal lock',
    unitsRedirected: ['RECON-BOT-01'],
    alternatives: [
      { label: 'Direct Room Entry', riskPct: 64, etaS: 34, selected: false },
      { label: 'Stand-off IR Threshold Hold', riskPct: 22, etaS: 19, selected: true }
    ]
  },
  {
    id: 'ai-trace-31',
    triggerTick: 31,
    title: 'SMK-301 Conflict → Optical Cross-Check & L2-VENT Replan',
    triggerReason:
      'SMK-301 flagged Conflicting; CAM-302 optical verification confirmed clear corridor.',
    confidencePct: 93,
    timeSavingsS: 18,
    riskScorePct: 21,
    riskReductionPct: 29,
    etaS: 22,
    impact: 'Prevents unnecessary search abort on Level 2 Medical Bay 301',
    unitsRedirected: ['L2-VENT'],
    alternatives: [
      { label: 'Abort 2F Search', riskPct: 50, etaS: 40, selected: false },
      { label: 'CAM-302 Verified Search Route', riskPct: 21, etaS: 22, selected: true }
    ]
  }
];

export function computeAiDecisionTraces(snapshot: DigitalTwinSnapshot): readonly AiDecisionTrace[] {
  return TRACE_CATALOG.filter((t) => t.triggerTick <= snapshot.tick);
}
