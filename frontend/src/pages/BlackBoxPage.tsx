import { useMemo, useState } from 'react';
import { Download, HardDrive, ShieldCheck } from 'lucide-react';
import { StatusBadge } from '../components/StatusBadge';
import type { ReplayAdapter } from '../services/ReplayAdapter';
import { useUiStore } from '../state/useUiStore';
import type { DigitalTwinSnapshot } from '../types/snapshot';
import { formatUtcTimestamp } from '../utils/formatters';

interface BlackBoxPageProps {
  readonly snapshot: DigitalTwinSnapshot;
  readonly replayAdapter: ReplayAdapter;
}

export default function BlackBoxPage({ snapshot, replayAdapter }: BlackBoxPageProps) {
  const [searchQuery, setSearchQuery] = useState('');
  const [categoryFilter, setCategoryFilter] = useState('All');

  const bookmarks = useUiStore((s) => s.bookmarks);
  const currentTick = useUiStore((s) => s.currentTick);
  const setCurrentTick = useUiStore((s) => s.setCurrentTick);
  const setReplayMode = useUiStore((s) => s.setReplayMode);
  const removeBookmark = useUiStore((s) => s.removeBookmark);

  const integrity = useMemo(() => replayAdapter.verifyIntegrity(), [replayAdapter]);
  const filteredEvents = useMemo(
    () => replayAdapter.filterTimeline(snapshot, searchQuery, categoryFilter),
    [replayAdapter, snapshot, searchQuery, categoryFilter]
  );

  const handleExport = () => {
    const json = replayAdapter.exportSnapshotJson(snapshot, 'Incident Commander (Read-Only)');
    const blob = new Blob([json], { type: 'application/json' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = `${snapshot.incidentId}-tick-${snapshot.tick}.json`;
    a.click();
    URL.revokeObjectURL(url);
  };

  return (
    <div className="space-y-4">
      <div className="flex flex-wrap items-center justify-between gap-2">
        <div className="flex items-center gap-2">
          <HardDrive className="h-4 w-4 text-fv-primary" aria-hidden="true" />
          <h1 className="text-base font-semibold text-fv-text">
            Emergency Black Box — Read-Only Incident Recorder & Replay
          </h1>
        </div>
        <div className="flex flex-wrap items-center gap-2">
          <StatusBadge
            tone={integrity.integrityOk ? 'success' : 'danger'}
            label={`FNV-1a Checksums: ${integrity.verifiedFrames}/${integrity.totalFrames} Verified`}
          />
          <StatusBadge tone="warning" label="Replay Locked: Commands Disabled" />
          <button
            type="button"
            onClick={handleExport}
            className="inline-flex min-h-[30px] items-center gap-1.5 rounded bg-fv-primary px-3 py-1 text-xs font-medium text-white"
          >
            <Download className="h-3.5 w-3.5" aria-hidden="true" />
            Export Snapshot JSON
          </button>
        </div>
      </div>

      {/* Integrity & Provenance Metadata */}
      <div className="grid grid-cols-1 gap-3 md:grid-cols-4">
        <div className="rounded border border-fv-border bg-fv-panel p-3 text-xs">
          <span className="text-fv-muted">Incident ID</span>
          <p className="mt-1 font-mono font-semibold text-fv-text">{snapshot.incidentId}</p>
        </div>
        <div className="rounded border border-fv-border bg-fv-panel p-3 text-xs">
          <span className="text-fv-muted">Contract / BSM / Graph</span>
          <p className="mt-1 font-mono font-semibold text-fv-text">
            v{snapshot.versions.contractVersion} / BSM v{snapshot.versions.bsmVersion} / G v
            {snapshot.versions.graphVersion}
          </p>
        </div>
        <div className="rounded border border-fv-border bg-fv-panel p-3 text-xs">
          <span className="text-fv-muted">Current Frame Timestamp</span>
          <p className="mt-1 font-mono text-fv-text">{formatUtcTimestamp(snapshot.timestampMs)}</p>
        </div>
        <div className="rounded border border-fv-border bg-fv-panel p-3 text-xs">
          <span className="text-fv-muted">FNV-1a Integrity Digest</span>
          <p className="mt-1 flex items-center gap-1 font-mono text-fv-success">
            <ShieldCheck className="h-3.5 w-3.5" aria-hidden="true" />
            {snapshot.checksumFnv1a}
          </p>
        </div>
      </div>

      <div className="grid grid-cols-1 gap-4 lg:grid-cols-12">
        {/* Bookmarks */}
        <section
          aria-label="Timeline Bookmarks"
          className="rounded-lg border border-fv-border bg-fv-panel p-3.5 text-xs shadow-fv-elevated lg:col-span-4"
        >
          <h2 className="font-semibold text-fv-text">Recorded Bookmarks</h2>
          <ul className="mt-2 space-y-1.5">
            {bookmarks.map((bm) => (
              <li
                key={bm.id}
                className={`flex items-center justify-between gap-2 rounded border px-2.5 py-1.5 ${
                  bm.tick === currentTick
                    ? 'border-fv-primary bg-fv-primary/15'
                    : 'border-fv-border bg-fv-secondary/40'
                }`}
              >
                <button
                  type="button"
                  onClick={() => {
                    setReplayMode(true);
                    setCurrentTick(bm.tick);
                  }}
                  className="text-left"
                >
                  <span className="font-mono text-[11px] text-fv-primary">Tick {bm.tick}</span>
                  <span className="block text-fv-text">{bm.label}</span>
                </button>
                <button
                  type="button"
                  onClick={() => removeBookmark(bm.id)}
                  aria-label={`Remove bookmark ${bm.label}`}
                  className="rounded px-1.5 py-0.5 text-[11px] text-fv-muted hover:text-fv-danger"
                >
                  Remove
                </button>
              </li>
            ))}
          </ul>
        </section>

        {/* Event Search, Filtering & Audit Table */}
        <section
          aria-label="Black Box Event Log"
          className="space-y-3 rounded-lg border border-fv-border bg-fv-panel p-3.5 text-xs shadow-fv-elevated lg:col-span-8"
        >
          <div className="flex flex-wrap items-center gap-2">
            <label htmlFor="blackbox-search" className="visually-hidden">
              Search events
            </label>
            <input
              id="blackbox-search"
              type="search"
              value={searchQuery}
              onChange={(e) => setSearchQuery(e.target.value)}
              placeholder="Search summary, source, or category..."
              className="min-w-[200px] flex-1 rounded border border-fv-border bg-fv-bg px-2.5 py-1.5 text-xs text-fv-text"
            />
            <label htmlFor="blackbox-category" className="visually-hidden">
              Filter by category
            </label>
            <select
              id="blackbox-category"
              value={categoryFilter}
              onChange={(e) => setCategoryFilter(e.target.value)}
              className="rounded border border-fv-border bg-fv-secondary px-2.5 py-1.5 text-xs text-fv-text"
            >
              <option value="All">All Categories</option>
              <option value="Sensor">Sensor</option>
              <option value="Hazard">Hazard</option>
              <option value="Mission">Mission</option>
              <option value="Responder">Responder</option>
              <option value="Replay">Replay</option>
            </select>
          </div>

          <div
            className="table-wrapper rounded border border-fv-border"
            tabIndex={0}
            role="region"
            aria-label="Audit events table"
          >
            <table className="w-full border-collapse text-left">
              <caption className="visually-hidden">Black Box Incident Audit Trail</caption>
              <thead className="bg-fv-secondary text-[11px] text-fv-muted">
                <tr>
                  <th scope="col" className="px-2.5 py-1.5">
                    Tick
                  </th>
                  <th scope="col" className="px-2.5 py-1.5">
                    Category
                  </th>
                  <th scope="col" className="px-2.5 py-1.5">
                    Source
                  </th>
                  <th scope="col" className="px-2.5 py-1.5">
                    Summary
                  </th>
                  <th scope="col" className="px-2.5 py-1.5">
                    Versions
                  </th>
                </tr>
              </thead>
              <tbody className="divide-y divide-fv-border">
                {filteredEvents.map((ev) => {
                  const catTone =
                    ev.category === 'Hazard'
                      ? 'danger'
                      : ev.category === 'Sensor'
                        ? 'warning'
                        : ev.category === 'Mission'
                          ? 'primary'
                          : ev.category === 'Responder'
                            ? 'success'
                            : 'muted';
                  return (
                    <tr key={ev.sequence} className="hover:bg-white/[0.03]">
                      <td className="px-2.5 py-1.5 font-mono tabular-nums">{ev.tick}</td>
                      <td className="px-2.5 py-1.5">
                        <StatusBadge tone={catTone} label={ev.category} />
                      </td>
                      <td className="px-2.5 py-1.5 font-mono text-[11px] text-fv-muted">
                        {ev.source}
                      </td>
                      <td className="px-2.5 py-1.5 text-fv-text">{ev.summary}</td>
                      <td className="px-2.5 py-1.5 font-mono text-[11px] tabular-nums text-fv-muted">
                        B{ev.bsmVersion}/G{ev.graphVersion}
                      </td>
                    </tr>
                  );
                })}
              </tbody>
            </table>
          </div>
        </section>
      </div>
    </div>
  );
}
