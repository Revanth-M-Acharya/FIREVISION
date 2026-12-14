import { useState } from 'react';
import { Check, Copy, FileText, Printer } from 'lucide-react';
import type { PrintableMissionReport } from './MissionReportEngine';

interface MissionReportPreviewProps {
  readonly report: PrintableMissionReport;
}

export function MissionReportPreview({ report }: MissionReportPreviewProps) {
  const [copied, setCopied] = useState(false);

  const handleCopy = () => {
    if (typeof navigator !== 'undefined' && navigator.clipboard?.writeText) {
      void navigator.clipboard.writeText(report.exportPlainText);
    }
    setCopied(true);
    setTimeout(() => setCopied(false), 1800);
  };

  return (
    <section
      aria-label="Printable Mission Report"
      className="flex h-full min-h-0 flex-col bg-[#0d1016] font-mono"
    >
      {/* Header + Export Ready Toolbar */}
      <div className="flex flex-wrap items-center justify-between gap-2 border-b border-[#2b313d] bg-[#11141c] px-3 py-1.5">
        <div className="flex items-center gap-1.5 text-[10px] font-bold uppercase tracking-wider text-blue-300">
          <FileText className="h-3.5 w-3.5 text-emerald-400" aria-hidden="true" />
          ICS Printable Mission Report • {report.reportId}
        </div>
        <div className="flex items-center gap-1.5 text-[9px]">
          <button
            type="button"
            onClick={handleCopy}
            className="inline-flex items-center gap-1 rounded-sm border border-[#2b313d] bg-[#0b0d12] px-2 py-0.5 text-gray-200 hover:border-blue-500"
          >
            {copied ? (
              <>
                <Check className="h-3 w-3 text-emerald-400" aria-hidden="true" />
                Copied
              </>
            ) : (
              <>
                <Copy className="h-3 w-3" aria-hidden="true" />
                Copy Export Text
              </>
            )}
          </button>
          <button
            type="button"
            onClick={() => {
              if (typeof window !== 'undefined' && typeof window.print === 'function') {
                window.print();
              }
            }}
            className="inline-flex items-center gap-1 rounded-sm border border-blue-600/70 bg-[#152033] px-2 py-0.5 text-blue-100 hover:bg-blue-800/40"
          >
            <Printer className="h-3 w-3" aria-hidden="true" />
            Print View
          </button>
        </div>
      </div>

      {/* Document Body */}
      <div className="min-h-0 flex-1 space-y-2.5 overflow-y-auto p-3 text-[9px]">
        <div className="grid grid-cols-2 gap-2 rounded-sm border border-[#2b313d] bg-[#101319] p-2.5 sm:grid-cols-4">
          <div>
            <div className="text-[8px] text-gray-400">SCENARIO</div>
            <div className="font-bold text-white">{report.scenarioTitle}</div>
          </div>
          <div>
            <div className="text-[8px] text-gray-400">COMMANDER</div>
            <div className="font-bold text-white">{report.commanderName}</div>
          </div>
          <div>
            <div className="text-[8px] text-gray-400">DURATION</div>
            <div className="font-bold text-white">{report.durationLabel}</div>
          </div>
          <div>
            <div className="text-[8px] text-gray-400">MISSION GRADE & SCORE</div>
            <div className="font-bold text-emerald-300">
              {report.missionGrade.grade} ({report.missionScore} / 1000)
            </div>
          </div>
        </div>

        <div className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
          <div className="mb-1 border-b border-[#1f242e] pb-1 text-[10px] font-bold uppercase text-gray-200">
            Objectives Summary
          </div>
          <ul className="space-y-1 text-gray-300">
            {report.objectivesSummary.map((o, i) => (
              <li key={i} className="flex justify-between">
                <span>{o.title}</span>
                <span className="font-bold text-blue-300">
                  {o.status} ({o.progressPct}%)
                </span>
              </li>
            ))}
          </ul>
        </div>

        <div className="grid grid-cols-1 gap-2.5 sm:grid-cols-2">
          <div className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
            <div className="mb-1 border-b border-[#1f242e] pb-1 text-[10px] font-bold uppercase text-emerald-300">
              Lessons & Strengths
            </div>
            <ul className="space-y-1 text-gray-200">
              {report.lessonsLearned.map((l, i) => (
                <li key={i}>+ {l}</li>
              ))}
            </ul>
          </div>
          <div className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
            <div className="mb-1 border-b border-[#1f242e] pb-1 text-[10px] font-bold uppercase text-amber-300">
              Command Recommendations
            </div>
            <ul className="space-y-1 text-gray-200">
              {report.recommendations.map((r, i) => (
                <li key={i}>• {r}</li>
              ))}
            </ul>
          </div>
        </div>

        <div className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
          <div className="mb-1 border-b border-[#1f242e] pb-1 text-[10px] font-bold uppercase text-gray-200">
            Decision & Chronological Event Log
          </div>
          <pre className="whitespace-pre-wrap text-[8px] leading-relaxed text-gray-300">
            {report.exportPlainText}
          </pre>
        </div>
      </div>
    </section>
  );
}
