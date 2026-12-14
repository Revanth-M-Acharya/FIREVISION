export type QnxIpcVerb = 'SEND' | 'RECEIVE' | 'REPLY';

export interface QnxIpcHop {
  readonly id: string;
  readonly stepIndex: number;
  readonly nodeName: string;
  readonly verb: QnxIpcVerb;
  readonly active: boolean;
  readonly latencyUs: number;
}

export interface QnxMicrokernelBlock {
  readonly id: string;
  readonly label: string;
  readonly active: boolean;
}

export interface QnxMessageFlowState {
  readonly hops: readonly QnxIpcHop[];
  readonly microkernelBlocks: readonly QnxMicrokernelBlock[];
  readonly activeHopIndex: number;
}

const IPC_PIPELINE_NODES: readonly { name: string; verb: QnxIpcVerb; latencyUs: number }[] = [
  { name: 'Sensor', verb: 'SEND', latencyUs: 12 },
  { name: 'Microkernel', verb: 'RECEIVE', latencyUs: 4 },
  { name: 'Building Service', verb: 'SEND', latencyUs: 18 },
  { name: 'Fire Engine', verb: 'RECEIVE', latencyUs: 22 },
  { name: 'Commander Tablet', verb: 'REPLY', latencyUs: 16 },
  { name: 'Radio', verb: 'SEND', latencyUs: 14 },
  { name: 'Mission Engine', verb: 'RECEIVE', latencyUs: 19 },
  { name: 'Digital Twin', verb: 'REPLY', latencyUs: 25 },
  { name: 'Display', verb: 'REPLY', latencyUs: 8 }
];

const MICROKERNEL_BLOCKS: readonly string[] = [
  'Microkernel',
  'Message Passing',
  'Interrupt Handler',
  'Scheduler',
  'Filesystem',
  'Networking',
  'Drivers',
  'User Processes'
];

export function evaluateQnxMessageFlow(missionElapsedS: number, tick: number): QnxMessageFlowState {
  const activeHopIndex = Math.floor(missionElapsedS * 2 + tick) % IPC_PIPELINE_NODES.length;

  const hops: QnxIpcHop[] = IPC_PIPELINE_NODES.map((node, idx) => ({
    id: `ipc-hop-${idx}`,
    stepIndex: idx,
    nodeName: node.name,
    verb: node.verb,
    active: idx === activeHopIndex,
    latencyUs: node.latencyUs
  }));

  const microkernelBlocks: QnxMicrokernelBlock[] = MICROKERNEL_BLOCKS.map((label, idx) => ({
    id: `mk-${idx}`,
    label,
    active: idx === activeHopIndex % MICROKERNEL_BLOCKS.length || idx === 0
  }));

  return {
    hops,
    microkernelBlocks,
    activeHopIndex
  };
}
