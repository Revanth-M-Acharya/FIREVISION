import { BookmarkPlus, Pause, Play, SkipBack, SkipForward } from 'lucide-react';
import { StatusBadge } from '../components/StatusBadge';
import { TOTAL_SCENARIO_TICKS } from '../hooks/useSnapshotStream';
import { useUiStore } from '../state/useUiStore';
import type { DigitalTwinSnapshot } from '../types/snapshot';
import { formatUtcTimestamp } from '../utils/formatters';

interface ReplayTimelineBarProps {
  readonly snapshot: DigitalTwinSnapshot;
}

export function ReplayTimelineBar({ snapshot }: ReplayTimelineBarProps) {
  const playing = useUiStore((s) => s.playing);
  const replayMode = useUiStore((s) => s.replayMode);
  const currentTick = useUiStore((s) => s.currentTick);
  const playbackRate = useUiStore((s) => s.playbackRate);

  const setPlaying = useUiStore((s) => s.setPlaying);
  const setReplayMode = useUiStore((s) => s.setReplayMode);
  const setCurrentTick = useUiStore((s) => s.setCurrentTick);
  const stepTick = useUiStore((s) => s.stepTick);
  const setPlaybackRate = useUiStore((s) => s.setPlaybackRate);
  const addBookmark = useUiStore((s) => s.addBookmark);

  return (
    <footer
      aria-label="Synchronized Incident Timeline and Replay Controls"
      className="flex flex-wrap items-center justify-between gap-3 border-t border-white/[0.06] bg-[#0b0c10]/95 px-4 py-1.5 text-xs backdrop-blur-md"
    >
      <div className="flex items-center gap-1.5">
        <button
          type="button"
          onClick={() => stepTick(-1, TOTAL_SCENARIO_TICKS - 1)}
          aria-label="Step backward one frame"
          title="Step backward one frame ([)"
          className="fv-btn fv-btn-secondary px-2 py-1"
        >
          <SkipBack className="h-3.5 w-3.5" aria-hidden="true" />
        </button>

        <button
          type="button"
          onClick={() => setPlaying(!playing)}
          title="Play or pause timeline (Space)"
          className="fv-btn fv-btn-primary px-2.5 py-1"
        >
          {playing ? (
            <>
              <Pause className="h-3.5 w-3.5" aria-hidden="true" />
              Pause
            </>
          ) : (
            <>
              <Play className="h-3.5 w-3.5" aria-hidden="true" />
              Play
            </>
          )}
        </button>

        <button
          type="button"
          onClick={() => stepTick(1, TOTAL_SCENARIO_TICKS - 1)}
          aria-label="Step forward one frame"
          title="Step forward one frame (])"
          className="fv-btn fv-btn-secondary px-2 py-1"
        >
          <SkipForward className="h-3.5 w-3.5" aria-hidden="true" />
        </button>

        <button
          type="button"
          onClick={() => addBookmark(currentTick, `Operator note @ tick ${currentTick}`)}
          title="Bookmark current incident frame"
          className="fv-btn fv-btn-secondary ml-1 px-2 py-1"
        >
          <BookmarkPlus className="h-3.5 w-3.5" aria-hidden="true" />
          Bookmark
        </button>
      </div>

      <div className="flex min-w-[220px] flex-1 items-center gap-3">
        <label htmlFor="timeline-scrubber" className="fv-type-telemetry text-[11px] text-fv-muted">
          Tick {currentTick}/{TOTAL_SCENARIO_TICKS - 1}
        </label>
        <input
          id="timeline-scrubber"
          type="range"
          min={0}
          max={TOTAL_SCENARIO_TICKS - 1}
          value={currentTick}
          onChange={(e) => setCurrentTick(Number(e.target.value))}
          className="h-1.5 flex-1 cursor-pointer accent-fv-primary"
        />
        <span className="fv-type-telemetry hidden text-[11px] text-fv-muted md:inline">
          {formatUtcTimestamp(snapshot.timestampMs)}
        </span>
      </div>

      <div className="flex items-center gap-2">
        <label htmlFor="replay-speed-select" className="visually-hidden">
          Playback rate
        </label>
        <select
          id="replay-speed-select"
          value={playbackRate}
          onChange={(e) => setPlaybackRate(Number(e.target.value))}
          className="fv-input min-h-[28px] bg-fv-secondary py-1 font-mono text-[11px]"
        >
          <option value={0.5}>0.5x</option>
          <option value={1}>1x</option>
          <option value={2}>2x</option>
        </select>

        <button
          type="button"
          onClick={() => setReplayMode(!replayMode)}
          aria-pressed={replayMode}
          title="Toggle read-only replay lock vs live simulation feed"
          className={`min-h-[28px] rounded px-2 py-1 text-[11px] font-medium transition-all duration-150 active:scale-[0.97] ${
            replayMode
              ? 'bg-fv-warning text-black'
              : 'border border-white/[0.08] bg-fv-secondary text-fv-muted hover:text-fv-text'
          }`}
        >
          {replayMode ? 'Replay Locked (Read-Only)' : 'Live Sim Feed'}
        </button>

        <StatusBadge
          tone="muted"
          label={`CRC ${snapshot.checksumFnv1a.slice(0, 8)}`}
          className="hidden sm:inline-flex"
        />
      </div>
    </footer>
  );
}
