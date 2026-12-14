import { Activity, Heart, MapPin, Radio, Shield, Thermometer, User, Wind } from 'lucide-react';
import { useMemo, useState } from 'react';
import type { IssueCommandInput } from '../../../state/useCommanderDecisionStore';
import type { CommandActionType, TeamAvailabilityInfo } from '../decisions/decisionTypes';
import type { EmergencyResponder, ResponderStatusKind, TeamUnitId } from '../tabletTeamModels';

interface TeamsManagementPanelProps {
  readonly responders: readonly EmergencyResponder[];
  readonly selectedResponderId: string | null;
  readonly missionElapsedS: number;
  readonly teamAvailability: Readonly<Record<TeamUnitId, TeamAvailabilityInfo>>;
  readonly onSelectResponder: (responder: EmergencyResponder) => void;
  readonly onIssueCommand: (input: IssueCommandInput) => void;
}

const STATUS_BADGE: Readonly<Record<ResponderStatusKind, string>> = {
  READY: 'border-emerald-700/70 bg-emerald-950/70 text-emerald-300',
  MOVING: 'border-blue-600/70 bg-blue-950/70 text-blue-300',
  SEARCHING: 'border-amber-600/70 bg-amber-950/70 text-amber-300',
  CONTAINING: 'border-amber-500/80 bg-amber-950 text-amber-200',
  SUPPRESSING: 'border-red-600/80 bg-red-950 text-red-300',
  RESCUING: 'border-red-500 bg-red-950 text-red-200',
  'MEDICAL SUPPORT': 'border-emerald-600/80 bg-emerald-950 text-emerald-200',
  EVACUATING: 'border-amber-600/70 bg-amber-950/70 text-amber-200',
  STANDBY: 'border-[#323946] bg-[#14171f] text-gray-300',
  OFFLINE: 'border-red-800 bg-red-950 text-red-400'
};

export function TeamsManagementPanel({
  responders,
  selectedResponderId,
  missionElapsedS,
  teamAvailability,
  onSelectResponder,
  onIssueCommand
}: TeamsManagementPanelProps) {
  const [teamFilter, setTeamFilter] = useState<TeamUnitId | 'ALL'>('ALL');
  const [floorFilter, setFloorFilter] = useState<string>('ALL');
  const [statusFilter, setStatusFilter] = useState<ResponderStatusKind | 'ALL'>('ALL');
  const [roleFilter, setRoleFilter] = useState<string>('ALL');
  const [healthFilter, setHealthFilter] = useState<'ALL' | 'OPTIMAL' | 'STRAIN'>('ALL');
  const [radioFilter, setRadioFilter] = useState<string>('ALL');
  const [searchText, setSearchText] = useState('');

  const roles = useMemo(
    () => Array.from(new Set(responders.map((r) => r.role))).sort(),
    [responders]
  );

  const filtered = useMemo(() => {
    const q = searchText.trim().toLowerCase();
    return responders.filter((r) => {
      if (teamFilter !== 'ALL' && r.team !== teamFilter) return false;
      if (floorFilter !== 'ALL' && String(r.floorId) !== floorFilter) return false;
      if (statusFilter !== 'ALL' && r.status !== statusFilter) return false;
      if (roleFilter !== 'ALL' && r.role !== roleFilter) return false;
      if (radioFilter !== 'ALL' && r.radioStatus !== radioFilter) return false;
      if (healthFilter === 'OPTIMAL' && r.healthPct < 90) return false;
      if (healthFilter === 'STRAIN' && r.healthPct >= 90) return false;
      if (q) {
        const hay =
          `${r.name} ${r.callsign} ${r.team} ${r.role} ${r.assignment} ${r.roomLabel} ${r.currentObjective}`.toLowerCase();
        if (!hay.includes(q)) return false;
      }
      return true;
    });
  }, [
    responders,
    teamFilter,
    floorFilter,
    statusFilter,
    roleFilter,
    radioFilter,
    healthFilter,
    searchText
  ]);

  const inspected: EmergencyResponder | null =
    (selectedResponderId ? responders.find((r) => r.id === selectedResponderId) : null) ??
    filtered[0] ??
    responders[0] ??
    null;

  return (
    <section
      aria-label="Emergency Team Management Console"
      className="flex min-h-[340px] flex-1 flex-col bg-[#0c0e12] text-[10px]"
    >
      {/* Filters Bar */}
      <div className="flex flex-wrap items-center gap-1.5 border-b border-[#2b313d] bg-[#111318] px-2.5 py-1.5">
        <input
          type="text"
          value={searchText}
          onChange={(e) => setSearchText(e.target.value)}
          aria-label="Filter responders by keyword"
          placeholder="Search responder, role, mission..."
          className="w-40 rounded-sm border border-[#2b313d] bg-[#090b0f] px-2 py-0.5 font-mono text-[9.5px] text-gray-200 placeholder:text-gray-500"
        />

        <select
          aria-label="Filter by team"
          value={teamFilter}
          onChange={(e) => setTeamFilter(e.target.value as TeamUnitId | 'ALL')}
          className="rounded-sm border border-[#2b313d] bg-[#090b0f] px-1.5 py-0.5 font-mono text-[9px] text-gray-200"
        >
          <option value="ALL">ALL TEAMS (7)</option>
          <option value="ALPHA TEAM">ALPHA TEAM</option>
          <option value="BRAVO TEAM">BRAVO TEAM</option>
          <option value="CHARLIE TEAM">CHARLIE TEAM</option>
          <option value="HAZMAT TEAM">HAZMAT TEAM</option>
          <option value="EMS TEAM">EMS TEAM</option>
          <option value="POLICE">POLICE</option>
          <option value="SECURITY">SECURITY</option>
        </select>

        <select
          aria-label="Filter by floor"
          value={floorFilter}
          onChange={(e) => setFloorFilter(e.target.value)}
          className="rounded-sm border border-[#2b313d] bg-[#090b0f] px-1.5 py-0.5 font-mono text-[9px] text-gray-200"
        >
          <option value="ALL">ALL FLOORS</option>
          <option value="1">Floor G (1)</option>
          <option value="2">Floor 1 (2)</option>
          <option value="3">Floor 2 (3)</option>
        </select>

        <select
          aria-label="Filter by status"
          value={statusFilter}
          onChange={(e) => setStatusFilter(e.target.value as ResponderStatusKind | 'ALL')}
          className="rounded-sm border border-[#2b313d] bg-[#090b0f] px-1.5 py-0.5 font-mono text-[9px] text-gray-200"
        >
          <option value="ALL">ALL STATUS</option>
          {Object.keys(STATUS_BADGE).map((st) => (
            <option key={st} value={st}>
              {st}
            </option>
          ))}
        </select>

        <select
          aria-label="Filter by role"
          value={roleFilter}
          onChange={(e) => setRoleFilter(e.target.value)}
          className="hidden rounded-sm border border-[#2b313d] bg-[#090b0f] px-1.5 py-0.5 font-mono text-[9px] text-gray-200 xl:block"
        >
          <option value="ALL">ALL ROLES</option>
          {roles.map((r) => (
            <option key={r} value={r}>
              {r}
            </option>
          ))}
        </select>

        <select
          aria-label="Filter by health"
          value={healthFilter}
          onChange={(e) => setHealthFilter(e.target.value as 'ALL' | 'OPTIMAL' | 'STRAIN')}
          className="hidden rounded-sm border border-[#2b313d] bg-[#090b0f] px-1.5 py-0.5 font-mono text-[9px] text-gray-200 xl:block"
        >
          <option value="ALL">ALL HEALTH</option>
          <option value="OPTIMAL">HEALTH ≥ 90%</option>
          <option value="STRAIN">STRAIN &lt; 90%</option>
        </select>

        <select
          aria-label="Filter by radio"
          value={radioFilter}
          onChange={(e) => setRadioFilter(e.target.value)}
          className="hidden rounded-sm border border-[#2b313d] bg-[#090b0f] px-1.5 py-0.5 font-mono text-[9px] text-gray-200 2xl:block"
        >
          <option value="ALL">ALL RADIO</option>
          <option value="Clear">Clear</option>
          <option value="TX Active">TX Active</option>
          <option value="Offline">Offline</option>
        </select>
      </div>

      {/* 2-Column Body: Individual Responder Roster (Left) + Large Unit Inspector (Right) */}
      <div className="grid min-h-0 flex-1 grid-cols-1 md:grid-cols-12">
        {/* Roster List */}
        <ul
          aria-label="Responder Roster List"
          className="flex flex-col divide-y divide-[#1a1f28] overflow-y-auto bg-[#090b0f] md:col-span-6 md:border-r md:border-[#2b313d]"
        >
          {filtered.slice(0, 60).map((r) => {
            const isSelected = inspected?.id === r.id;
            return (
              <li key={r.id}>
                <button
                  type="button"
                  onClick={() => onSelectResponder(r)}
                  aria-pressed={isSelected}
                  className={`w-full px-2.5 py-2 text-left transition-colors ${
                    isSelected ? 'bg-[#172033]' : 'hover:bg-[#12161f]'
                  }`}
                >
                  <div className="flex items-center justify-between gap-1 font-mono text-[9.5px]">
                    <span className="font-bold text-white">{r.name}</span>
                    <span
                      className={`rounded-sm border px-1 py-0.2 text-[8.5px] font-bold ${STATUS_BADGE[r.status]}`}
                    >
                      {r.status}
                    </span>
                  </div>
                  <div className="mt-0.5 flex items-center justify-between font-mono text-[8.5px] text-gray-400">
                    <span>
                      {r.team} • {r.role}
                    </span>
                    <span className="text-amber-300">
                      FL {r.floorId} • {r.roomLabel}
                    </span>
                  </div>
                  <div className="mt-1 flex items-center gap-3 font-mono text-[8.5px] text-gray-300">
                    <span>HR {r.heartRateBpm} bpm</span>
                    <span>AIR {r.scbaAirPct}%</span>
                    <span>TEMP {r.bodyTempC}°C</span>
                    <span className="ml-auto text-blue-300">
                      {r.etaS > 0 ? `ETA ${r.etaS}s` : 'ON SCENE'}
                    </span>
                  </div>
                </button>
              </li>
            );
          })}
        </ul>

        {/* Large Unit Inspector */}
        <aside
          aria-label="Unit Inspector"
          className="flex flex-col justify-between overflow-y-auto bg-[#101319] p-3 md:col-span-6"
        >
          {inspected ? (
            <div className="space-y-2.5">
              {/* Top Profile Card with Photo Placeholder */}
              <div className="flex items-start gap-2.5 border-b border-[#232834] pb-2">
                <div
                  aria-label="Responder Photo Placeholder"
                  className="flex h-12 w-12 shrink-0 flex-col items-center justify-center rounded-sm border border-[#323946] bg-[#0b0d12] font-mono text-[8px] text-gray-400"
                >
                  <User className="h-5 w-5 text-blue-400" aria-hidden="true" />
                  <span>{inspected.callsign}</span>
                </div>
                <div className="min-w-0 flex-1">
                  <div className="flex flex-wrap items-center justify-between gap-1">
                    <h3 className="truncate font-semibold text-white">{inspected.name}</h3>
                    <span
                      className={`rounded-sm border px-1.5 py-0.2 font-mono text-[8.5px] font-bold ${STATUS_BADGE[inspected.status]}`}
                    >
                      {inspected.status}
                    </span>
                  </div>
                  <div className="mt-0.5 font-mono text-[9.5px] text-amber-300">
                    {inspected.rank} • {inspected.role} • {inspected.team}
                  </div>
                  <div className="mt-0.5 font-mono text-[9px] text-gray-400">
                    Last Seen: {inspected.lastSeenLabel} • Mission Elapsed: {inspected.missionTimeS}
                    s
                  </div>
                </div>
              </div>

              {/* Vitals & Readiness Grid */}
              <div className="grid grid-cols-4 gap-1.5 font-mono text-[9px]">
                <div className="rounded-sm border border-[#232834] bg-[#0b0d12] p-1.5">
                  <div className="flex items-center gap-1 text-gray-400">
                    <Shield className="h-2.5 w-2.5 text-emerald-400" aria-hidden="true" />
                    HEALTH
                  </div>
                  <div className="mt-0.5 text-[11px] font-bold text-emerald-300">
                    {inspected.healthPct}%
                  </div>
                </div>
                <div className="rounded-sm border border-[#232834] bg-[#0b0d12] p-1.5">
                  <div className="flex items-center gap-1 text-gray-400">
                    <Heart className="h-2.5 w-2.5 text-red-400" aria-hidden="true" />
                    HEART
                  </div>
                  <div className="mt-0.5 text-[11px] font-bold text-white">
                    {inspected.heartRateBpm} bpm
                  </div>
                </div>
                <div className="rounded-sm border border-[#232834] bg-[#0b0d12] p-1.5">
                  <div className="flex items-center gap-1 text-gray-400">
                    <Thermometer className="h-2.5 w-2.5 text-amber-400" aria-hidden="true" />
                    TEMP
                  </div>
                  <div className="mt-0.5 text-[11px] font-bold text-amber-200">
                    {inspected.bodyTempC}°C
                  </div>
                </div>
                <div className="rounded-sm border border-[#232834] bg-[#0b0d12] p-1.5">
                  <div className="flex items-center gap-1 text-gray-400">
                    <Wind className="h-2.5 w-2.5 text-blue-400" aria-hidden="true" />
                    SCBA AIR
                  </div>
                  <div className="mt-0.5 text-[11px] font-bold text-blue-300">
                    {inspected.scbaAirPct}%
                  </div>
                </div>
              </div>

              {/* Location, Assignment, Objective & Radio */}
              <dl className="divide-y divide-[#1b202a] font-mono text-[9.5px]">
                <div className="flex justify-between gap-2 py-1">
                  <dt className="flex items-center gap-1 text-gray-400">
                    <MapPin className="h-3 w-3" aria-hidden="true" /> Location
                  </dt>
                  <dd className="text-right text-gray-100">
                    FL {inspected.floorId} • {inspected.roomLabel} ({inspected.x}, {inspected.z})
                  </dd>
                </div>
                <div className="flex justify-between gap-2 py-1">
                  <dt className="flex items-center gap-1 text-gray-400">
                    <Activity className="h-3 w-3" aria-hidden="true" /> Assignment
                  </dt>
                  <dd className="text-right text-amber-300">{inspected.assignment}</dd>
                </div>
                <div className="flex justify-between gap-2 py-1">
                  <dt className="text-gray-400">Objective</dt>
                  <dd className="text-right text-gray-200">{inspected.currentObjective}</dd>
                </div>
                <div className="flex justify-between gap-2 py-1">
                  <dt className="flex items-center gap-1 text-gray-400">
                    <Radio className="h-3 w-3" aria-hidden="true" /> Radio Status
                  </dt>
                  <dd className="text-right text-emerald-300">{inspected.radioStatus}</dd>
                </div>
              </dl>

              <div className="rounded-sm border border-[#232834] bg-[#0b0d12] p-2 font-mono text-[9px]">
                <div className="font-semibold text-gray-400">LAST RADIO TRANSMISSION</div>
                <div className="mt-0.5 text-gray-200">
                  &ldquo;{inspected.lastRadioTransmission}&rdquo;
                </div>
              </div>

              <div className="grid grid-cols-2 gap-2 font-mono text-[9px]">
                <div className="rounded-sm border border-[#232834] bg-[#0b0d12] p-1.5">
                  <div className="font-semibold text-gray-400">EQUIPMENT</div>
                  <ul className="mt-1 space-y-0.5 text-gray-300">
                    {inspected.equipment.map((eq) => (
                      <li key={eq}>• {eq}</li>
                    ))}
                  </ul>
                </div>
                <div className="rounded-sm border border-[#232834] bg-[#0b0d12] p-1.5">
                  <div className="font-semibold text-gray-400">MISSION HISTORY</div>
                  <ul className="mt-1 space-y-0.5 text-gray-300">
                    {inspected.missionHistory.map((h) => (
                      <li key={h}>• {h}</li>
                    ))}
                  </ul>
                </div>
              </div>

              {/* Unit Inspector Quick Actions */}
              {(() => {
                const avail = teamAvailability[inspected.team];
                const quickActions: readonly { label: string; cmd: CommandActionType }[] = [
                  { label: 'Dispatch', cmd: 'Dispatch Team' },
                  { label: 'Recall', cmd: 'Recall Team' },
                  { label: 'Hold', cmd: 'Hold Position' },
                  { label: 'Support', cmd: 'Split Team' },
                  { label: 'Medical', cmd: 'Request EMS' }
                ];
                return (
                  <div className="rounded-sm border border-[#252a35] bg-[#0b0d12] p-2 font-mono">
                    <div className="mb-1.5 flex items-center justify-between text-[8.5px]">
                      <span className="font-semibold text-gray-300">
                        UNIT QUICK ACTIONS ({inspected.team})
                      </span>
                      <span className={avail.available ? 'text-emerald-400' : 'text-amber-300'}>
                        {avail.executionStage} • {avail.reason}
                      </span>
                    </div>
                    <div className="flex flex-wrap gap-1">
                      {quickActions.map((qa) => (
                        <button
                          key={qa.label}
                          type="button"
                          disabled={!avail.available && qa.cmd !== 'Recall Team'}
                          onClick={() =>
                            onIssueCommand({
                              missionElapsedS,
                              command: qa.cmd,
                              team: inspected.team,
                              targetLabel: inspected.roomLabel,
                              floorId: inspected.floorId
                            })
                          }
                          className={`rounded-sm border px-2 py-1 text-[9px] font-semibold ${
                            avail.available || qa.cmd === 'Recall Team'
                              ? 'border-blue-500/80 bg-[#152035] text-blue-200 hover:bg-blue-900'
                              : 'cursor-not-allowed border-[#252a35] bg-[#111318] text-gray-500 opacity-50'
                          }`}
                        >
                          {qa.label}
                        </button>
                      ))}
                    </div>
                  </div>
                );
              })()}
            </div>
          ) : (
            <div className="font-mono text-gray-500">Select a responder to inspect.</div>
          )}
        </aside>
      </div>
    </section>
  );
}
