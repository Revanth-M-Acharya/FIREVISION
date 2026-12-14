import { CheckCircle2, Lock, Radio, Search, ShieldCheck, Volume2 } from 'lucide-react';
import { useEffect, useMemo, useRef, useState } from 'react';
import type {
  MissionRadioState,
  RadioChannelId,
  RadioPriority,
  RadioTransmission
} from '../../../director/radio/radioTypes';

interface CommunicationsPanelProps {
  readonly radioState: MissionRadioState;
  readonly onAcknowledge: (transmissionId: string) => void;
  readonly onMarkRead: (transmissionId: string) => void;
}

const PRIORITY_STYLE: Readonly<Record<RadioPriority, { badge: string; border: string }>> = {
  INFO: {
    badge: 'border-blue-600/70 bg-blue-950/70 text-blue-300',
    border: 'border-l-blue-500'
  },
  WARNING: {
    badge: 'border-amber-600/70 bg-amber-950/70 text-amber-300',
    border: 'border-l-amber-500'
  },
  CRITICAL: {
    badge: 'border-red-600/80 bg-red-950 text-red-300',
    border: 'border-l-red-500'
  },
  EMERGENCY: {
    badge: 'border-red-500 bg-red-950 text-red-200 animate-pulse',
    border: 'border-l-red-600'
  },
  MISSION_COMPLETE: {
    badge: 'border-emerald-600/80 bg-emerald-950 text-emerald-300',
    border: 'border-l-emerald-500'
  }
};

export function CommunicationsPanel({
  radioState,
  onAcknowledge,
  onMarkRead
}: CommunicationsPanelProps) {
  const [selectedChannel, setSelectedChannel] = useState<RadioChannelId | 'ALL'>('ALL');
  const [selectedPriority, setSelectedPriority] = useState<RadioPriority | 'ALL'>('ALL');
  const [searchQuery, setSearchQuery] = useState('');
  const [selectedTxId, setSelectedTxId] = useState<string | null>(null);
  const [autoScroll, setAutoScroll] = useState(true);
  const feedContainerRef = useRef<HTMLDivElement | null>(null);

  const filteredTransmissions = useMemo(() => {
    const q = searchQuery.trim().toLowerCase();
    return radioState.delivered.filter((tx) => {
      if (selectedChannel !== 'ALL' && tx.channel !== selectedChannel) return false;
      if (selectedPriority !== 'ALL' && tx.priority !== selectedPriority) return false;
      if (q) {
        const hay =
          `${tx.speaker} ${tx.channel} ${tx.transcript} ${tx.location} ${tx.targetTeam} ${tx.missionTimeLabel}`.toLowerCase();
        if (!hay.includes(q)) return false;
      }
      return true;
    });
  }, [radioState.delivered, selectedChannel, selectedPriority, searchQuery]);

  // Reverse chronological option: show newest at top or bottom cleanly with auto-scroll
  const displayList = useMemo(() => {
    // Windowed slice for 60 FPS virtualization of arbitrarily long logs
    return filteredTransmissions.slice(-80);
  }, [filteredTransmissions]);

  const activeTx: RadioTransmission | null =
    (selectedTxId
      ? radioState.delivered.find((t) => t.id === selectedTxId)
      : radioState.activeTransmission) ??
    radioState.activeTransmission ??
    displayList[displayList.length - 1] ??
    null;

  useEffect(() => {
    if (autoScroll && feedContainerRef.current) {
      feedContainerRef.current.scrollTop = feedContainerRef.current.scrollHeight;
    }
  }, [displayList.length, autoScroll]);

  return (
    <section
      aria-label="Emergency Dispatch Communications Terminal"
      className="flex min-h-[340px] flex-1 flex-col bg-[#0c0e12] text-[10px]"
    >
      {/* Dispatch Filter & Search Header */}
      <div className="flex flex-wrap items-center justify-between gap-2 border-b border-[#2b313d] bg-[#111318] px-2.5 py-1.5">
        <div className="flex items-center gap-1.5 font-semibold uppercase tracking-wider text-gray-200">
          <Radio className="h-3.5 w-3.5 text-amber-400" aria-hidden="true" />
          <span>Emergency Radio Dispatch</span>
        </div>

        <div className="flex flex-wrap items-center gap-1.5">
          <div className="relative flex items-center">
            <Search
              className="pointer-events-none absolute left-1.5 h-3 w-3 text-gray-500"
              aria-hidden="true"
            />
            <input
              type="text"
              value={searchQuery}
              onChange={(e) => setSearchQuery(e.target.value)}
              aria-label="Search radio log"
              placeholder="Search transcript / unit..."
              className="w-36 rounded-sm border border-[#2b313d] bg-[#090b0f] py-0.5 pl-5 pr-1.5 font-mono text-[9.5px] text-gray-200 placeholder:text-gray-500 focus:border-blue-500 focus:outline-none"
            />
          </div>

          <select
            value={selectedPriority}
            onChange={(e) => setSelectedPriority(e.target.value as RadioPriority | 'ALL')}
            aria-label="Filter radio priority"
            className="rounded-sm border border-[#2b313d] bg-[#090b0f] px-1.5 py-0.5 font-mono text-[9.5px] text-gray-200"
          >
            <option value="ALL">ALL PRIO</option>
            <option value="INFO">INFO</option>
            <option value="WARNING">WARNING</option>
            <option value="CRITICAL">CRITICAL</option>
            <option value="EMERGENCY">EMERGENCY</option>
            <option value="MISSION_COMPLETE">COMPLETE</option>
          </select>

          <button
            type="button"
            onClick={() => setAutoScroll((v) => !v)}
            aria-pressed={autoScroll}
            className={`rounded-sm border px-1.5 py-0.5 font-mono text-[9px] ${
              autoScroll
                ? 'border-blue-500 bg-blue-950/60 text-blue-200'
                : 'border-[#2b313d] bg-[#161920] text-gray-400'
            }`}
          >
            Auto-Scroll: {autoScroll ? 'ON' : 'OFF'}
          </button>
        </div>
      </div>

      {/* 3-Pane Dispatch Grid: LEFT Channels | CENTER Live Feed | RIGHT Details */}
      <div className="grid min-h-0 flex-1 grid-cols-1 md:grid-cols-12">
        {/* LEFT: Channel List */}
        <aside
          aria-label="Radio Channels"
          className="flex flex-col border-b border-[#2b313d] bg-[#101319] md:col-span-3 md:border-b-0 md:border-r"
        >
          <div className="flex items-center justify-between border-b border-[#232834] px-2 py-1 font-mono text-[9px] text-gray-400">
            <span>CHANNELS (12)</span>
            <button
              type="button"
              onClick={() => setSelectedChannel('ALL')}
              className={`rounded-sm px-1 ${selectedChannel === 'ALL' ? 'bg-blue-600 text-white' : 'text-gray-400 hover:text-white'}`}
            >
              ALL
            </button>
          </div>
          <ul className="flex-1 divide-y divide-[#1a1f28] overflow-y-auto">
            {radioState.channels.map((ch) => {
              const isSelected = selectedChannel === ch.id;
              return (
                <li key={ch.id}>
                  <button
                    type="button"
                    onClick={() => setSelectedChannel(ch.id)}
                    aria-pressed={isSelected}
                    className={`w-full px-2 py-1.5 text-left transition-colors ${
                      isSelected ? 'bg-[#1a2233]' : 'hover:bg-[#151922]'
                    }`}
                  >
                    <div className="flex items-center justify-between gap-1 font-mono text-[9.5px]">
                      <span className="flex items-center gap-1.5 truncate font-semibold text-gray-100">
                        <span
                          className={`h-1.5 w-1.5 shrink-0 rounded-full ${
                            ch.activeStatus === 'ALERT' ? 'animate-pulse' : ''
                          }`}
                          style={{ backgroundColor: ch.colorHex }}
                        />
                        {ch.name}
                      </span>
                      {ch.unreadCount > 0 && (
                        <span className="rounded-sm bg-red-600 px-1 font-bold text-white">
                          {ch.unreadCount}
                        </span>
                      )}
                    </div>
                    <div className="mt-0.5 flex items-center justify-between font-mono text-[8.5px] text-gray-400">
                      <span className="truncate">{ch.currentSpeaker}</span>
                      <span
                        className={
                          ch.activeStatus === 'TX ACTIVE'
                            ? 'text-emerald-400'
                            : ch.activeStatus === 'ALERT'
                              ? 'text-red-400'
                              : 'text-gray-500'
                        }
                      >
                        {ch.activeStatus}
                      </span>
                    </div>
                  </button>
                </li>
              );
            })}
          </ul>
        </aside>

        {/* CENTER: Live Radio Feed & History */}
        <div
          ref={feedContainerRef}
          aria-label="Live Radio Feed"
          className="flex flex-col gap-1.5 overflow-y-auto bg-[#08090c] p-2 md:col-span-5"
        >
          {displayList.map((tx, idx) => {
            const isNewest = idx === displayList.length - 1;
            const isSelected = activeTx?.id === tx.id;
            const pStyle = PRIORITY_STYLE[tx.priority];
            return (
              <button
                key={tx.id}
                type="button"
                onClick={() => {
                  setSelectedTxId(tx.id);
                  onMarkRead(tx.id);
                }}
                className={`w-full rounded-sm border border-[#252a35] border-l-2 ${pStyle.border} p-2 text-left transition-colors ${
                  isSelected
                    ? 'bg-[#171d2a] ring-1 ring-blue-500/60'
                    : isNewest
                      ? 'bg-[#131720]'
                      : 'bg-[#0e1117] hover:bg-[#141821]'
                }`}
              >
                <div className="flex flex-wrap items-center justify-between gap-1 font-mono text-[9px]">
                  <div className="flex items-center gap-1.5">
                    <span className="font-bold text-amber-400">{tx.missionTimeLabel}</span>
                    <span className="font-bold text-white">{tx.channel}</span>
                    <span className="text-gray-400">• {tx.speaker}</span>
                  </div>
                  <span className={`rounded-sm border px-1 py-0.2 font-semibold ${pStyle.badge}`}>
                    {tx.priority}
                  </span>
                </div>
                <p className="mt-1 text-[10.5px] leading-snug text-gray-100">
                  &ldquo;{tx.transcript}&rdquo;
                </p>
                <div className="mt-1 flex items-center justify-between font-mono text-[8.5px] text-gray-500">
                  <span>
                    {tx.kind} • Target: {tx.targetTeam}
                  </span>
                  <span
                    className={
                      tx.status === 'Acknowledged'
                        ? 'text-emerald-400'
                        : tx.requiresAcknowledgement
                          ? 'text-amber-400'
                          : 'text-gray-400'
                    }
                  >
                    {tx.status.toUpperCase()}
                  </span>
                </div>
              </button>
            );
          })}
        </div>

        {/* RIGHT: Selected Transmission Details */}
        <aside
          aria-label="Selected Transmission Details"
          className="flex flex-col justify-between border-t border-[#2b313d] bg-[#101319] p-2.5 md:col-span-4 md:border-l md:border-t-0"
        >
          {activeTx ? (
            <div className="space-y-2 overflow-y-auto">
              <div className="flex items-center justify-between border-b border-[#232834] pb-1.5">
                <span className="font-semibold uppercase tracking-wider text-gray-200">
                  Transmission Detail
                </span>
                <span
                  className={`rounded-sm border px-1.5 py-0.5 font-mono text-[8.5px] ${PRIORITY_STYLE[activeTx.priority].badge}`}
                >
                  {activeTx.priority}
                </span>
              </div>

              <div className="rounded-sm border border-[#232834] bg-[#0b0d12] p-2">
                <div className="flex items-center justify-between font-mono text-[9px] text-gray-400">
                  <span className="inline-flex items-center gap-1 text-blue-300">
                    <Volume2 className="h-3 w-3" aria-hidden="true" />
                    {activeTx.audioPlaceholder}
                  </span>
                  <span>Tick {activeTx.storyTick}</span>
                </div>
                <p className="mt-1.5 text-[11px] font-medium leading-relaxed text-white">
                  &ldquo;{activeTx.transcript}&rdquo;
                </p>
              </div>

              <dl className="divide-y divide-[#1b202a] font-mono text-[9.5px]">
                {[
                  { k: 'Speaker', v: `${activeTx.speaker} (${activeTx.role})` },
                  { k: 'Channel', v: activeTx.channel },
                  { k: 'Type', v: activeTx.kind },
                  { k: 'Mission Time', v: activeTx.missionTimeLabel },
                  { k: 'Location', v: activeTx.location },
                  { k: 'Target Team', v: activeTx.targetTeam },
                  { k: 'Chapter', v: `Ch ${activeTx.chapterIndex + 1} — ${activeTx.chapterTitle}` },
                  { k: 'Status', v: activeTx.status }
                ].map((r) => (
                  <div key={r.k} className="flex items-center justify-between gap-2 py-1">
                    <dt className="text-gray-400">{r.k}</dt>
                    <dd className="text-right text-gray-100">{r.v}</dd>
                  </div>
                ))}
              </dl>

              {activeTx.requiresAcknowledgement && (
                <button
                  type="button"
                  disabled={activeTx.status === 'Acknowledged'}
                  onClick={() => onAcknowledge(activeTx.id)}
                  className={`flex w-full items-center justify-center gap-1.5 rounded-sm border py-1.5 font-mono text-[10px] font-semibold uppercase transition-colors ${
                    activeTx.status === 'Acknowledged'
                      ? 'cursor-default border-emerald-700/70 bg-emerald-950/60 text-emerald-300'
                      : 'border-amber-500 bg-amber-600 text-black hover:bg-amber-500'
                  }`}
                >
                  <CheckCircle2 className="h-3.5 w-3.5" aria-hidden="true" />
                  {activeTx.status === 'Acknowledged' ? 'Acknowledged (UI Logged)' : 'Acknowledge'}
                </button>
              )}
            </div>
          ) : (
            <div className="font-mono text-[10px] text-gray-500">No transmission selected.</div>
          )}

          {/* Upcoming Transmission Queue Preview */}
          <div className="mt-2 border-t border-[#232834] pt-2">
            <div className="font-mono text-[9px] font-semibold uppercase text-gray-400">
              Pending Queue ({radioState.queue.length})
            </div>
            {radioState.queue[0] ? (
              <div className="mt-1 truncate font-mono text-[9px] text-gray-400">
                Next {radioState.queue[0].missionTimeLabel}: {radioState.queue[0].channel} —{' '}
                {radioState.queue[0].speaker}
              </div>
            ) : (
              <div className="mt-1 font-mono text-[9px] text-emerald-400">
                All scenario transmissions delivered.
              </div>
            )}
          </div>
        </aside>
      </div>

      {/* BOTTOM: Radio Status Bar */}
      <div
        aria-label="Radio System Status"
        className="flex flex-wrap items-center justify-between gap-2 border-t border-[#2b313d] bg-[#0a0c10] px-2.5 py-1 font-mono text-[9px] text-gray-300"
      >
        <div className="flex flex-wrap items-center gap-2.5">
          <span>
            UNREAD <strong className="text-amber-400">{radioState.unreadCount}</strong>
          </span>
          <span>
            PENDING ACK <strong className="text-red-400">{radioState.pendingAckCount}</strong>
          </span>
          <span>
            QUEUE <strong className="text-blue-400">{radioState.queue.length}</strong>
          </span>
          <span>
            PRIO <strong className="text-white">{radioState.highestPriority}</strong>
          </span>
        </div>

        <div className="flex flex-wrap items-center gap-2.5">
          <span>
            SIG{' '}
            <strong className="text-emerald-400">
              {radioState.radioHealth.signalStrengthDbm} dBm
            </strong>
          </span>
          <span className="inline-flex items-center gap-1 text-blue-300">
            <Lock className="h-2.5 w-2.5" aria-hidden="true" />
            {radioState.radioHealth.encryptedLink}
          </span>
          <span className="hidden xl:inline text-gray-400">
            {radioState.radioHealth.qnxMessaging} • {radioState.radioHealth.networkLatencyMs}ms
          </span>
          <span className="inline-flex items-center gap-1 text-emerald-400">
            <ShieldCheck className="h-2.5 w-2.5" aria-hidden="true" />
            {radioState.radioHealth.radioHealth} ({radioState.radioHealth.packetIntegrityPct}%)
          </span>
        </div>
      </div>
    </section>
  );
}
