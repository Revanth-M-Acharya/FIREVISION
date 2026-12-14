import type {
  LiveBuildingAnalysis,
  PredictionForecastOutput,
  PredictionStepPoint
} from './advisorTypes';

export function buildPredictionForecast(
  analysis: LiveBuildingAnalysis,
  missionElapsedS: number
): PredictionForecastOutput {
  const baseHazard = Math.max(
    12,
    Math.round((analysis.victimRiskPct + analysis.responderRiskPct) / 2)
  );

  const offsets: readonly { label: PredictionStepPoint['offsetLabel']; sec: number }[] = [
    { label: '30 sec', sec: 30 },
    { label: '60 sec', sec: 60 },
    { label: '90 sec', sec: 90 },
    { label: '120 sec', sec: 120 }
  ];

  const timeline: PredictionStepPoint[] = offsets.map((o, idx) => {
    const stepFactor = idx + 1;
    const noActionRisk = Math.min(99, Math.round(baseHazard + stepFactor * 11));
    const recRisk = Math.max(8, Math.round(baseHazard - stepFactor * 9));
    const altRisk = Math.min(90, Math.max(14, Math.round(baseHazard - stepFactor * 3)));

    const noActionNote =
      idx === 0
        ? 'Smoke spreads into adjacent corridor'
        : idx === 1
          ? 'Visibility drops below safe entry threshold'
          : idx === 2
            ? 'Flashover / critical escalation window'
            : 'Severe structural & survivability degradation';

    const recommendedNote =
      idx === 0
        ? 'Assigned team reaches isolation threshold'
        : idx === 1
          ? 'Plume contained inside origin zone'
          : idx === 2
            ? 'Thermal gradient stabilizes rapidly'
            : 'Occupant survivability > 92%, recovery ready';

    return {
      offsetLabel: o.label,
      noActionRiskPct: noActionRisk,
      recommendedRiskPct: recRisk,
      alternativeRiskPct: altRisk,
      noActionNote,
      recommendedNote
    };
  });

  const estStabilizeS = Math.max(25, 110 - Math.round(missionElapsedS * 0.4));
  const missionOutcomeForecast = `Recommended trajectory projects full containment in ~${estStabilizeS}s with structural stability ${analysis.structuralStabilityPct}% and zero responder casualties.`;

  return {
    timeline,
    missionOutcomeForecast
  };
}
