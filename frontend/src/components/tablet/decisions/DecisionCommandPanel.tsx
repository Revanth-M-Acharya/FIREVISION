import { AlertTriangle, CheckCircle2, Clock, ShieldAlert } from 'lucide-react';
import { useState } from 'react';
import type { IssueCommandInput } from '../../../state/useCommanderDecisionStore';
import type { DigitalTwinSnapshot } from '../../../types/snapshot';
import { formatDurationSeconds } from '../../../utils/formatters';
import type { TabletOperationsModel, TeamUnitId } from '../tabletTeamModels';
import { validateResourceAvailability } from './CommanderDecisionEngine';
import type {
  CommandActionType,
  EvaluatedDecisionState,
  FacilitySystemStates,
  IssuedCommandRecord,
  ResourceRequirementKind
} from './decisionTypes';

interface DecisionCommandPanelProps {
  readonly missionElapsedS: number;
  readonly decisionState: EvaluatedDecisionState;
  readonly operations: TabletOperationsModel;
  readonly snapshot: DigitalTwinSnapshot;
  readonly issuedCommands: readonly IssuedCommandRecord[];
  readonly facilitySystems: FacilitySystemStates;
  readonly onIssueCommand: (input: IssueCommandInput) => void;
}

const DIRECT_COMMANDS: readonly {
  command: CommandActionType;
  resource: ResourceRequirementKind;
  defaultTarget: string;
}[] = [
  { command: 'Dispatch Team', resource: 'SCBA', defaultTarget: 'Incident Origin' },
  { command: 'Recall Team', resource: 'Access', defaultTarget: 'South Apron' },
  { command: 'Split Team', resource: 'SCBA', defaultTarget: 'East/West Flanks' },
  { command: 'Hold Position', resource: 'Access', defaultTarget: 'Stair-B Staging' },
  { command: 'Evacuate Floor', resource: 'Access', defaultTarget: 'Level 2 Wing' },
  { command: 'Seal Fire Door', resource: 'Access', defaultTarget: 'Fire Door FD-12' },
  { command: 'Lock Zone', resource: 'Access', defaultTarget: 'Zone 201' },
  { command: 'Unlock Zone', resource: 'Access', defaultTarget: 'Zone 201' },
  { command: 'Close Dampers', resource: 'Power', defaultTarget: 'AHU-L2 Dampers' },
  { command: 'Open Ventilation', resource: 'Power', defaultTarget: 'Rooftop Purge' },
  { command: 'Activate Positive Pressure', resource: 'Power', defaultTarget: 'Stairwell B' },
  { command: 'Shutdown HVAC', resource: 'Power', defaultTarget: 'Main HVAC Plant' },
  { command: 'Enable Sprinklers', resource: 'Water', defaultTarget: 'Zone 201 Risers' },
  { command: 'Disable Sprinklers', resource: 'Access', defaultTarget: 'Zone 201 Risers' },
  { command: 'Isolate Power', resource: 'Power', defaultTarget: '480V Switchgear' },
  { command: 'Restore Power', resource: 'Power', defaultTarget: '480V Switchgear' },
  { command: 'Request EMS', resource: 'Medical', defaultTarget: 'South Triage Bay' },
  { command: 'Request Police', resource: 'Access', defaultTarget: 'Perimeter Gate' },
  { command: 'Request HazMat', resource: 'Foam', defaultTarget: 'Origin Containment' },
  { command: 'Prioritize Rescue', resource: 'SCBA', defaultTarget: 'Victim Location' },
  { command: 'Prioritize Containment', resource: 'Water', defaultTarget: 'Fire Boundary' },
  { command: 'Declare Safe Zone', resource: 'Access', defaultTarget: 'Muster Zone A' }
];

const TEAM_LIST: readonly TeamUnitId[] = [
  'ALPHA TEAM',
  'BRAVO TEAM',
  'CHARLIE TEAM',
  'HAZMAT TEAM',
  'EMS TEAM',
  'POLICE',
  'SECURITY'
];

export function DecisionCommandPanel({
  missionElapsedS,
  decisionState,
  operations,
  snapshot,
  issuedCommands,
  facilitySystems,
  onIssueCommand
}: DecisionCommandPanelProps) {
  const [selectedTeam, setSelectedTeam] = useState<TeamUnitId>('ALPHA TEAM');
  const [selectedFloor, setSelectedFloor] = useState<number>(2);

  const activeCp = decisionState.activeCheckpoint;
  const teamAvail = decisionState.teamAvailability[selectedTeam];

  return (
    <section
      aria-label="Commander Decision Engine Console"
      className="flex min-h-[340px] flex-1 flex-col bg-[#0c0e12] text-[10px]"
    >
      {/* Live QNX Feedback Strip */}
      <div className="flex flex-wrap items-center justify-between gap-2 border-b border-[#2b313d] bg-[#111318] px-3 py-1.5">
        <div className="flex items-center gap-1.5">
          <ShieldAlert className="h-3.5 w-3.5 text-amber-400" aria-hidden="true" />
          <span className="font-semibold uppercase tracking-wider text-gray-200">
            Command & Decision Engine
          </span>
        </div>
        <span className="truncate font-mono text-[9.5px] text-blue-300">
          {decisionState.latestFeedback}
        </span>
      </div>

      <div className="flex-1 space-y-3 overflow-y-auto p-2.5">
        {/* Active Decision Checkpoint */}
        {activeCp ? (
          <div
            aria-label="Active Decision Checkpoint"
            className="rounded-sm border border-amber-600/70 bg-[#14120d] p-2.5"
          >
            <div className="flex flex-wrap items-center justify-between gap-2 border-b border-[#2c271b] pb-1.5">
              <div>
                <span className="mr-1.5 rounded-sm bg-red-600 px-1.5 py-0.5 font-mono text-[8.5px] font-bold text-white">
                  DECISION #{activeCp.order} • {activeCp.priority}
                </span>
                <span className="font-semibold text-white">{activeCp.title}</span>
              </div>
              <span className="inline-flex items-center gap-1 rounded-sm border border-amber-500/70 bg-amber-950/70 px-1.5 py-0.5 font-mono text-[9.5px] font-bold text-amber-300">
                <Clock className="h-3 w-3" aria-hidden="true" />
                Expires in {formatDurationSeconds(decisionState.remainingWindowS)}
              </span>
            </div>

            <p className="mt-1.5 text-[10.5px] text-gray-200">{activeCp.situationSummary}</p>

            {/* QNX Recommendation Box (Advisory Only) */}
            <div className="mt-2 rounded-sm border border-blue-700/60 bg-[#0b1220] p-2">
              <div className="flex flex-wrap items-center justify-between gap-1 font-mono text-[9px]">
                <span className="font-bold text-blue-300">QNX RECOMMENDATION (ADVISORY ONLY)</span>
                <span className="text-emerald-300">
                  Confidence {activeCp.qnxRecommendation.confidencePct}% • ETA{' '}
                  {activeCp.qnxRecommendation.etaLabel}
                </span>
              </div>
              <div className="mt-1 font-semibold text-white">
                {activeCp.qnxRecommendation.suggestedAction}
              </div>
              <div className="mt-0.5 text-[9.5px] text-gray-300">
                Reason: {activeCp.qnxRecommendation.reason}
              </div>
            </div>

            {/* Metadata + Risks */}
            <div className="mt-2 flex flex-wrap gap-2 font-mono text-[9px] text-gray-300">
              <span>Floors: F{activeCp.affectedFloors.join(', F')}</span>
              <span>• Rec Time: {activeCp.recommendedTimeLabel}</span>
              <span>• Risks: {activeCp.currentRisks.join('; ')}</span>
            </div>

            {/* Decision Choice Buttons */}
            <div className="mt-2.5 grid grid-cols-1 gap-1.5 sm:grid-cols-3">
              {activeCp.options.map((opt) => {
                const avail = decisionState.teamAvailability[opt.team];
                const resCheck = validateResourceAvailability(
                  opt.requiredResource,
                  operations,
                  snapshot
                );
                const canExecute = avail.available && resCheck.ok;
                return (
                  <button
                    key={opt.id}
                    type="button"
                    disabled={!canExecute}
                    onClick={() =>
                      onIssueCommand({
                        missionElapsedS,
                        command: opt.command,
                        team: opt.team,
                        targetLabel: opt.targetLabel,
                        floorId: opt.floorId,
                        checkpointId: activeCp.id,
                        optionId: opt.id,
                        feedbackText: opt.feedbackText,
                        resultText: opt.resultText,
                        warning: !opt.followsQnx
                      })
                    }
                    className={`flex flex-col items-start rounded-sm border p-2 text-left transition-colors ${
                      !canExecute
                        ? 'cursor-not-allowed border-[#2b313d] bg-[#111318] opacity-50'
                        : opt.followsQnx
                          ? 'border-blue-500/80 bg-[#131d30] hover:bg-[#1a2742]'
                          : 'border-[#323946] bg-[#14171f] hover:border-amber-500'
                    }`}
                  >
                    <span className="font-semibold text-white">{opt.label}</span>
                    <span className="mt-0.5 font-mono text-[8.5px] text-amber-300">
                      {opt.team} → {opt.targetLabel}
                    </span>
                    <span className="mt-0.5 font-mono text-[8px] text-gray-400">
                      {!avail.available
                        ? `Unavailable: ${avail.reason}`
                        : !resCheck.ok
                          ? resCheck.reason
                          : opt.followsQnx
                            ? 'Matches QNX Recommendation'
                            : 'Alternative Commander Option'}
                    </span>
                  </button>
                );
              })}
            </div>
          </div>
        ) : (
          <div className="flex items-center justify-between rounded-sm border border-[#252a35] bg-[#101319] px-3 py-2 font-mono text-[9.5px] text-gray-300">
            <span className="inline-flex items-center gap-1.5">
              <CheckCircle2 className="h-3.5 w-3.5 text-emerald-400" aria-hidden="true" />
              No active decision window expiring. Issue direct tactical commands below or monitor
              checkpoints.
            </span>
            <span className="text-gray-400">
              {Object.keys(decisionState.checkpoints).length} Scenario Checkpoints
            </span>
          </div>
        )}

        {/* 7-Stage Command Confirmation Pipeline */}
        <div className="rounded-sm border border-[#252a35] bg-[#101319] p-2">
          <div className="mb-1.5 flex items-center justify-between font-mono text-[9px] text-gray-400">
            <span>COMMAND EXECUTION PIPELINE</span>
            <span className="text-emerald-300">
              Sprinklers: {facilitySystems.sprinklersEnabled ? 'ON' : 'AUTO'} • Fire Doors:{' '}
              {facilitySystems.fireDoorsSealed ? 'SEALED' : 'OPEN'} • Power:{' '}
              {facilitySystems.powerIsolated ? 'ISOLATED' : 'LIVE'}
            </span>
          </div>
          <div className="grid grid-cols-7 gap-1 font-mono text-[8px]">
            {decisionState.confirmationPipeline.map((stage, idx) => {
              const reached = decisionState.latestConfirmationIndex >= idx;
              return (
                <div
                  key={stage}
                  className={`rounded-sm border px-1 py-1 text-center ${
                    reached
                      ? 'border-emerald-600/80 bg-emerald-950/60 text-emerald-200'
                      : 'border-[#222834] bg-[#0b0d12] text-gray-500'
                  }`}
                >
                  {stage}
                </div>
              );
            })}
          </div>
        </div>

        {/* Direct Commander Action Console (All 22 Commands with Validation & Cooldown) */}
        <div className="rounded-sm border border-[#252a35] bg-[#101319] p-2.5">
          <div className="mb-2 flex flex-wrap items-center justify-between gap-2 border-b border-[#222834] pb-1.5">
            <span className="font-mono text-[9.5px] font-semibold uppercase text-gray-200">
              Direct Tactical Command Console
            </span>
            <div className="flex items-center gap-2 font-mono text-[9px]">
              <select
                aria-label="Target Command Team"
                value={selectedTeam}
                onChange={(e) => setSelectedTeam(e.target.value as TeamUnitId)}
                className="rounded-sm border border-[#2b313d] bg-[#090b0f] px-1.5 py-0.5 text-gray-100"
              >
                {TEAM_LIST.map((t) => (
                  <option key={t} value={t}>
                    {t}
                  </option>
                ))}
              </select>
              <select
                aria-label="Target Command Floor"
                value={selectedFloor}
                onChange={(e) => setSelectedFloor(Number(e.target.value))}
                className="rounded-sm border border-[#2b313d] bg-[#090b0f] px-1.5 py-0.5 text-gray-100"
              >
                <option value={1}>Floor G (1)</option>
                <option value={2}>Floor 1 (2)</option>
                <option value={3}>Floor 2 (3)</option>
              </select>
              <span
                className={`rounded-sm border px-1.5 py-0.5 ${
                  teamAvail.available
                    ? 'border-emerald-700 bg-emerald-950/60 text-emerald-300'
                    : 'border-amber-700 bg-amber-950/60 text-amber-300'
                }`}
              >
                {teamAvail.available
                  ? `${selectedTeam}: READY`
                  : `${selectedTeam}: ${teamAvail.reason} (${teamAvail.cooldownRemainingS}s)`}
              </span>
            </div>
          </div>

          <div className="grid grid-cols-2 gap-1 sm:grid-cols-4">
            {DIRECT_COMMANDS.map((cmdItem) => {
              const resCheck = validateResourceAvailability(cmdItem.resource, operations, snapshot);
              const enabled = teamAvail.available && resCheck.ok;
              return (
                <button
                  key={cmdItem.command}
                  type="button"
                  disabled={!enabled}
                  onClick={() =>
                    onIssueCommand({
                      missionElapsedS,
                      command: cmdItem.command,
                      team: selectedTeam,
                      targetLabel: cmdItem.defaultTarget,
                      floorId: selectedFloor
                    })
                  }
                  title={
                    !teamAvail.available
                      ? `Team unavailable: ${teamAvail.reason}`
                      : !resCheck.ok
                        ? resCheck.reason
                        : `Execute ${cmdItem.command} with ${selectedTeam}`
                  }
                  className={`rounded-sm border px-1.5 py-1 text-left font-mono text-[8.5px] transition-colors ${
                    enabled
                      ? 'border-[#323946] bg-[#151821] text-gray-100 hover:border-blue-500 hover:bg-[#1a2233]'
                      : 'cursor-not-allowed border-[#222834] bg-[#0e1015] text-gray-500 opacity-55'
                  }`}
                >
                  {cmdItem.command}
                </button>
              );
            })}
          </div>
        </div>

        {/* Permanent Command History Log */}
        <div
          aria-label="Mission Command History"
          className="rounded-sm border border-[#252a35] bg-[#090b0f] p-2"
        >
          <div className="mb-1 flex items-center justify-between font-mono text-[9px] font-semibold uppercase text-gray-300">
            <span>Permanent Command History ({issuedCommands.length})</span>
            {decisionState.expiredCheckpointIds.length > 0 && (
              <span className="inline-flex items-center gap-1 text-amber-400">
                <AlertTriangle className="h-3 w-3" aria-hidden="true" />
                {decisionState.expiredCheckpointIds.length} Unanswered Window(s)
              </span>
            )}
          </div>
          {issuedCommands.length === 0 ? (
            <div className="font-mono text-[9px] text-gray-500">
              No commander orders issued yet. Decisions and direct commands are recorded permanently
              for the After Action Report.
            </div>
          ) : (
            <div className="overflow-x-auto">
              <table className="w-full text-left font-mono text-[8.5px]">
                <thead className="border-b border-[#222834] text-gray-400">
                  <tr>
                    <th className="py-1 pr-2">Time</th>
                    <th className="py-1 pr-2">Commander</th>
                    <th className="py-1 pr-2">Command</th>
                    <th className="py-1 pr-2">Team</th>
                    <th className="py-1 pr-2">Target</th>
                    <th className="py-1 pr-2">Status</th>
                    <th className="py-1">Result</th>
                  </tr>
                </thead>
                <tbody className="divide-y divide-[#1a1f28]">
                  {[...issuedCommands].reverse().map((cmd) => (
                    <tr key={cmd.id}>
                      <td className="py-1 pr-2 text-amber-400">{cmd.issuedTimeLabel}</td>
                      <td className="py-1 pr-2 text-gray-300">{cmd.commander}</td>
                      <td className="py-1 pr-2 font-semibold text-white">{cmd.command}</td>
                      <td className="py-1 pr-2 text-blue-300">{cmd.team}</td>
                      <td className="py-1 pr-2 text-gray-300">{cmd.targetLabel}</td>
                      <td className="py-1 pr-2 text-emerald-300">{cmd.status}</td>
                      <td className="py-1 text-gray-300">{cmd.resultSummary}</td>
                    </tr>
                  ))}
                </tbody>
              </table>
            </div>
          )}
        </div>
      </div>
    </section>
  );
}
