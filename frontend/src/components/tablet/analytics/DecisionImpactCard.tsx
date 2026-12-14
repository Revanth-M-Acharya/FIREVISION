import type { DecisionImpactRecord, PostObjectiveReviewRecord } from './DecisionImpactEngine';

interface DecisionImpactCardProps {
  readonly impacts: readonly DecisionImpactRecord[];
  readonly postObjectiveReviews: readonly PostObjectiveReviewRecord[];
}

export function DecisionImpactCard({ impacts, postObjectiveReviews }: DecisionImpactCardProps) {
  return (
    <div className="space-y-2.5 font-mono">
      {/* Per-Decision Immediate / Delayed / Potential / Strategic Impact Cards */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-1.5 border-b border-[#1f242e] pb-1 text-[10px] font-bold uppercase tracking-wider text-gray-200">
          Commander Decision Impact Cards ({impacts.length})
        </div>

        {impacts.length === 0 ? (
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] p-2 text-[9px] text-gray-400">
            No Commander commands issued yet. Select actions in the Decisions tab to inspect
            multi-stage consequences.
          </div>
        ) : (
          <div className="space-y-1.5">
            {impacts.map((imp) => (
              <article
                key={imp.id}
                className={`rounded-sm border p-2 text-[9px] ${
                  imp.positive
                    ? 'border-emerald-700/70 bg-[#0d1612]'
                    : 'border-red-700/70 bg-[#1a0d10]'
                }`}
              >
                <div className="flex flex-wrap items-center justify-between gap-2">
                  <span className="font-bold text-white">
                    [{imp.timestampLabel}] {imp.decisionTitle}
                  </span>
                  <div className="flex items-center gap-1.5">
                    <span className="rounded-sm border border-current/40 px-1.5 py-0.5 text-[8px] font-bold uppercase">
                      {imp.resultLabel}
                    </span>
                    <span
                      className={`font-bold ${imp.positive ? 'text-emerald-300' : 'text-red-300'}`}
                    >
                      {imp.scoreDelta >= 0 ? `+${imp.scoreDelta}` : imp.scoreDelta}
                    </span>
                  </div>
                </div>
                <div className="mt-1 grid grid-cols-1 gap-1 text-[9px] text-gray-200 sm:grid-cols-2">
                  <div>
                    <span className="text-gray-400">Immediate: </span>
                    {imp.immediateConsequence}
                  </div>
                  <div>
                    <span className="text-gray-400">Delayed: </span>
                    {imp.delayedConsequence}
                  </div>
                  <div>
                    <span className="text-gray-400">Potential: </span>
                    {imp.potentialConsequence}
                  </div>
                  <div>
                    <span className="text-gray-400">Strategic: </span>
                    {imp.strategicConsequence}
                  </div>
                </div>
              </article>
            ))}
          </div>
        )}
      </section>

      {/* Post-Decision Objective Reviews */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-1.5 border-b border-[#1f242e] pb-1 text-[10px] font-bold uppercase tracking-wider text-gray-200">
          Post-Objective Consequence Reviews ({postObjectiveReviews.length})
        </div>
        {postObjectiveReviews.length === 0 ? (
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] p-2 text-[9px] text-gray-400">
            Completed or failed objectives will display post-action evaluations here.
          </div>
        ) : (
          <div className="space-y-1.5">
            {postObjectiveReviews.map((rev) => (
              <div
                key={rev.objectiveId}
                className="rounded-sm border border-[#222833] bg-[#0b0d12] p-2 text-[9px]"
              >
                <div className="flex flex-wrap items-center justify-between gap-2 font-bold text-gray-100">
                  <span>{rev.title}</span>
                  <span className="text-blue-300">{rev.result}</span>
                </div>
                <div className="mt-0.5 text-gray-300">What happened: {rev.whatHappened}</div>
                <div className="text-gray-400">Why: {rev.why}</div>
                <div className="text-emerald-300">Alternative: {rev.betterAlternative}</div>
              </div>
            ))}
          </div>
        )}
      </section>
    </div>
  );
}
