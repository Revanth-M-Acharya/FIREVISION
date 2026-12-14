import { Lock, ShieldCheck } from 'lucide-react';

interface CommanderAuthenticationProps {
  readonly commanderName: string;
  readonly scenarioTitle: string;
  readonly missionType: string;
  readonly granted: boolean;
}

export function CommanderAuthentication({
  commanderName,
  scenarioTitle,
  missionType,
  granted
}: CommanderAuthenticationProps) {
  return (
    <div
      aria-label="Commander Authentication"
      className="mx-auto max-w-md rounded-sm border border-[#2b313d] bg-[#0d1118] p-4 font-mono"
    >
      <div className="mb-2 flex items-center justify-between border-b border-[#1f2633] pb-1.5 text-[10px]">
        <div className="flex items-center gap-1.5 font-bold uppercase tracking-wider text-blue-300">
          <Lock className="h-3.5 w-3.5 text-amber-400" aria-hidden="true" />
          COMMANDER LOGIN
        </div>
        <span className="text-[8px] text-gray-400">ICS CLEARANCE VERIFICATION</span>
      </div>

      <div className="space-y-1.5 text-[10px]">
        <div className="flex justify-between">
          <span className="text-gray-400">Commander Name</span>
          <span className="font-bold text-white">{commanderName}</span>
        </div>
        <div className="flex justify-between">
          <span className="text-gray-400">Current Scenario</span>
          <span className="font-bold text-blue-200">{scenarioTitle}</span>
        </div>
        <div className="flex justify-between">
          <span className="text-gray-400">Mission Type</span>
          <span className="text-gray-200">{missionType}</span>
        </div>
        <div className="flex justify-between">
          <span className="text-gray-400">Facility</span>
          <span className="text-gray-200">ASTRAFORGE AMC-01</span>
        </div>
        <div className="flex justify-between">
          <span className="text-gray-400">Security Level</span>
          <span className="text-amber-300">ICS LEVEL-5 • AUTHORIZED</span>
        </div>
      </div>

      <div
        className={`mt-3 flex items-center justify-center gap-2 rounded-sm border py-1.5 text-[11px] font-bold uppercase tracking-widest transition-colors duration-200 ${
          granted
            ? 'border-emerald-500 bg-emerald-950/70 text-emerald-300'
            : 'border-[#2b313d] bg-[#131822] text-amber-300'
        }`}
      >
        <ShieldCheck className="h-4 w-4" aria-hidden="true" />
        {granted ? 'ACCESS GRANTED' : 'AUTHENTICATING CREDENTIALS...'}
      </div>
    </div>
  );
}
