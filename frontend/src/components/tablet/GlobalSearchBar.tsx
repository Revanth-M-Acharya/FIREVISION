import { Search, X } from 'lucide-react';
import { useMemo, useRef, useState } from 'react';
import type { EmergencyResponder } from './tabletTeamModels';
import type { TacticalEntity } from './tabletTypes';

export interface GlobalSearchMatch {
  readonly id: string;
  readonly category: string;
  readonly label: string;
  readonly subLabel: string;
  readonly floorId: number;
  readonly roomId?: number;
  readonly responderId?: string;
}

interface GlobalSearchBarProps {
  readonly responders: readonly EmergencyResponder[];
  readonly entities: readonly TacticalEntity[];
  readonly onSelectResult: (match: GlobalSearchMatch) => void;
}

export function GlobalSearchBar({ responders, entities, onSelectResult }: GlobalSearchBarProps) {
  const [query, setQuery] = useState('');
  const [expanded, setExpanded] = useState(false);
  const inputRef = useRef<HTMLInputElement>(null);

  const matches = useMemo<readonly GlobalSearchMatch[]>(() => {
    const q = query.trim().toLowerCase();
    if (!q) return [];
    const out: GlobalSearchMatch[] = [];

    for (const r of responders) {
      const hay =
        `${r.name} ${r.callsign} ${r.team} ${r.role} ${r.equipment.join(' ')}`.toLowerCase();
      if (hay.includes(q)) {
        out.push({
          id: `sr-${r.id}`,
          category: 'Responder / Team',
          label: r.name,
          subLabel: `${r.team} • FL ${r.floorId} (${r.roomLabel})`,
          floorId: r.floorId,
          roomId: r.roomId,
          responderId: r.id
        });
      }
    }

    for (const e of entities) {
      const hay = `${e.name} ${e.kind} ${e.code} ${e.summary}`.toLowerCase();
      if (hay.includes(q)) {
        out.push({
          id: `se-${e.id}`,
          category: e.kind,
          label: e.name,
          subLabel: `FL ${e.floorId} • ${e.status}`,
          floorId: e.floorId,
          roomId: e.roomId
        });
      }
    }

    return out.slice(0, 12);
  }, [query, responders, entities]);

  const isOpen = expanded || query.length > 0;

  return (
    <div className="relative flex items-center justify-end bg-[#0e1015] px-3 py-1">
      <div
        className={`flex items-center gap-2 rounded bg-[#141820] px-2 py-1 transition-all duration-150 ${
          isOpen ? 'w-full' : 'w-8 overflow-hidden'
        }`}
      >
        <button
          type="button"
          aria-label="Toggle Search"
          onClick={() => {
            setExpanded((prev) => !prev);
            window.setTimeout(() => inputRef.current?.focus(), 0);
          }}
          className="shrink-0 text-gray-400 hover:text-white"
        >
          <Search className="h-3.5 w-3.5" aria-hidden="true" />
        </button>
        <input
          ref={inputRef}
          type="text"
          value={query}
          onFocus={() => setExpanded(true)}
          onBlur={() => {
            if (!query) setExpanded(false);
          }}
          onChange={(e) => setQuery(e.target.value)}
          aria-label="Global Tactical Search"
          placeholder="Search responders, rooms, floors, hazards..."
          className={`bg-transparent text-xs text-gray-100 placeholder:text-gray-500 focus:outline-none ${
            isOpen ? 'flex-1' : 'w-0 opacity-0'
          }`}
        />
        {query && (
          <button
            type="button"
            aria-label="Clear global search"
            onClick={() => {
              setQuery('');
              setExpanded(false);
            }}
            className="shrink-0 text-gray-400 hover:text-white"
          >
            <X className="h-3.5 w-3.5" aria-hidden="true" />
          </button>
        )}
      </div>

      {matches.length > 0 && (
        <ul
          aria-label="Global Search Results"
          className="absolute left-2 right-2 top-full z-30 mt-0.5 max-h-56 divide-y divide-[#1f242e] overflow-y-auto rounded-sm border border-[#323946] bg-[#111318] shadow-lg"
        >
          {matches.map((m) => (
            <li key={m.id}>
              <button
                type="button"
                onClick={() => {
                  onSelectResult(m);
                  setQuery('');
                }}
                className="flex w-full items-center justify-between gap-2 px-2.5 py-1.5 text-left hover:bg-[#1a2233]"
              >
                <div>
                  <span className="mr-2 rounded-sm bg-[#1e2636] px-1 py-0.2 font-mono text-[8.5px] font-bold text-amber-300">
                    {m.category.toUpperCase()}
                  </span>
                  <span className="font-mono text-[10px] font-semibold text-white">{m.label}</span>
                </div>
                <span className="font-mono text-[9px] text-gray-400">{m.subLabel}</span>
              </button>
            </li>
          ))}
        </ul>
      )}
    </div>
  );
}
