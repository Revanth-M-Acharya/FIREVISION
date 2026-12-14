import type { EmergencyResourceItem, ResourceStockState } from '../tabletTeamModels';

interface ResourcesPanelProps {
  readonly resources: readonly EmergencyResourceItem[];
}

const STOCK_STYLE: Readonly<Record<ResourceStockState, string>> = {
  Available: 'border-emerald-700/70 bg-emerald-950/60 text-emerald-300',
  Reserved: 'border-blue-600/70 bg-blue-950/60 text-blue-300',
  'In Use': 'border-amber-600/70 bg-amber-950/60 text-amber-300',
  'Low Stock': 'border-red-600/80 bg-red-950/80 text-red-300',
  Unavailable: 'border-[#323946] bg-[#12141a] text-gray-500'
};

export function ResourcesPanel({ resources }: ResourcesPanelProps) {
  return (
    <section
      aria-label="Emergency Resource Management"
      className="flex min-h-[340px] flex-1 flex-col bg-[#0c0e12] text-[10px]"
    >
      <div className="flex items-center justify-between border-b border-[#2b313d] bg-[#111318] px-3 py-1.5">
        <span className="font-semibold uppercase tracking-wider text-gray-200">
          Emergency Resource Inventory
        </span>
        <span className="font-mono text-[9px] text-gray-400">
          {resources.length} tracked asset pools
        </span>
      </div>

      <div className="grid flex-1 grid-cols-1 gap-2 overflow-y-auto p-2.5 sm:grid-cols-2">
        {resources.map((res) => {
          const pct = Math.round((res.available / Math.max(1, res.total)) * 100);
          return (
            <div
              key={res.id}
              className="flex flex-col justify-between rounded-sm border border-[#252a35] bg-[#101319] p-2.5"
            >
              <div className="flex items-start justify-between gap-2">
                <div>
                  <div className="font-semibold text-white">{res.name}</div>
                  <div className="font-mono text-[9px] text-gray-400">
                    {res.category} • {res.assignedTo}
                  </div>
                </div>
                <span
                  className={`rounded-sm border px-1.5 py-0.5 font-mono text-[8.5px] font-bold ${STOCK_STYLE[res.status]}`}
                >
                  {res.status}
                </span>
              </div>

              <div className="mt-2">
                <div className="flex items-center justify-between font-mono text-[9.5px] text-gray-200">
                  <span>
                    {res.available} / {res.total} {res.unit}
                  </span>
                  <span>{pct}% remaining</span>
                </div>
                <div className="mt-1 h-1.5 w-full overflow-hidden rounded-sm bg-[#1b202a]">
                  <div
                    className={`h-full ${
                      pct <= 25 ? 'bg-red-500' : pct <= 55 ? 'bg-amber-500' : 'bg-emerald-500'
                    }`}
                    style={{ width: `${pct}%` }}
                  />
                </div>
              </div>
            </div>
          );
        })}
      </div>
    </section>
  );
}
