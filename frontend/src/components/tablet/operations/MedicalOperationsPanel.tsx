import { HeartPulse } from 'lucide-react';
import type { MedicalOperationsState } from '../tabletTeamModels';

interface MedicalOperationsPanelProps {
  readonly medical: MedicalOperationsState;
}

export function MedicalOperationsPanel({ medical }: MedicalOperationsPanelProps) {
  return (
    <section
      aria-label="Medical Operations Panel (Read-Only)"
      className="flex min-h-[340px] flex-1 flex-col bg-[#0c0e12] text-[10px]"
    >
      <div className="flex items-center justify-between border-b border-[#2b313d] bg-[#111318] px-3 py-1.5">
        <div className="flex items-center gap-1.5 font-semibold uppercase tracking-wider text-gray-200">
          <HeartPulse className="h-3.5 w-3.5 text-red-400" aria-hidden="true" />
          <span>Medical & Casualty Tracking (Read-Only)</span>
        </div>
        <span className="font-mono text-[9px] text-emerald-400">{medical.ambulanceStatus}</span>
      </div>

      <div className="flex-1 space-y-3 overflow-y-auto p-3">
        {/* Key Medical Metrics Grid */}
        <div className="grid grid-cols-2 gap-2 font-mono sm:grid-cols-4">
          <div className="rounded-sm border border-[#252a35] bg-[#101319] p-2">
            <div className="text-[8.5px] text-gray-400">RESPONDER INJURIES</div>
            <div className="mt-0.5 text-sm font-bold text-emerald-400">
              {medical.responderInjuries}
            </div>
          </div>
          <div className="rounded-sm border border-[#252a35] bg-[#101319] p-2">
            <div className="text-[8.5px] text-gray-400">CRITICAL PERSONNEL</div>
            <div className="mt-0.5 text-sm font-bold text-red-400">{medical.criticalPersonnel}</div>
          </div>
          <div className="rounded-sm border border-[#252a35] bg-[#101319] p-2">
            <div className="text-[8.5px] text-gray-400">CASUALTY COUNT</div>
            <div className="mt-0.5 text-sm font-bold text-amber-300">{medical.casualtyCount}</div>
          </div>
          <div className="rounded-sm border border-[#252a35] bg-[#101319] p-2">
            <div className="text-[8.5px] text-gray-400">HOSPITAL TRANSFERS</div>
            <div className="mt-0.5 text-sm font-bold text-blue-300">
              {medical.hospitalTransfers}
            </div>
          </div>
        </div>

        {/* Status & Treatment Progress */}
        <div className="rounded-sm border border-[#252a35] bg-[#101319] p-2.5 font-mono">
          <div className="flex items-center justify-between text-[9.5px]">
            <span className="text-gray-400">MEDICAL TEAM STATUS</span>
            <span className="font-semibold text-white">{medical.medicalTeamStatus}</span>
          </div>
          <div className="mt-2 flex items-center justify-between text-[9px] text-gray-400">
            <span>ALS TREATMENT PROGRESS</span>
            <span className="text-emerald-300">{medical.treatmentProgressPct}%</span>
          </div>
          <div className="mt-1 h-1.5 w-full overflow-hidden rounded-sm bg-[#1b202a]">
            <div
              className="h-full bg-emerald-500 transition-all"
              style={{ width: `${medical.treatmentProgressPct}%` }}
            />
          </div>
        </div>

        {/* Live Medical Timeline */}
        <div className="rounded-sm border border-[#252a35] bg-[#0a0c10] p-2.5">
          <div className="mb-1.5 font-mono text-[9px] font-semibold uppercase text-gray-300">
            Live Medical Timeline
          </div>
          <ul className="divide-y divide-[#1a1f28] font-mono text-[9.5px]">
            {medical.medicalTimeline.map((ev) => (
              <li key={ev.id} className="flex items-start gap-2 py-1.5">
                <span className="shrink-0 text-amber-400">{ev.timeLabel}</span>
                <span
                  className={
                    ev.severity === 'critical'
                      ? 'text-red-300'
                      : ev.severity === 'warning'
                        ? 'text-amber-200'
                        : ev.severity === 'success'
                          ? 'text-emerald-300'
                          : 'text-gray-300'
                  }
                >
                  {ev.summary}
                </span>
              </li>
            ))}
          </ul>
        </div>
      </div>
    </section>
  );
}
