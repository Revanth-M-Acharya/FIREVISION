export type BootStageNumber = 1 | 2 | 3 | 4 | 5 | 6 | 7;

export interface BootTimelineSnapshot {
  readonly elapsedMs: number;
  readonly stage: BootStageNumber;
  readonly showStage1Header: boolean;
  readonly terminalLinesVisible: number;
  readonly loadingBarsPct: readonly number[];
  readonly statusCardsVisible: number;
  readonly authGranted: boolean;
  readonly completed: boolean;
}

export const BOOT_TOTAL_DURATION_MS = 9600;

export const BOOT_TERMINAL_LINES: readonly string[] = [
  'Initializing Kernel... OK',
  'Loading IPC Services... OK',
  'Starting Sensor Manager... OK',
  'Starting Building Intelligence... OK',
  'Loading Digital Twin... OK',
  'Initializing Emergency Network... OK',
  'Verifying Building Database... OK',
  'Loading Tactical Commander... OK',
  'Checking Secure Communications... OK',
  'Mission Package Loaded',
  'System Ready'
];

export const BOOT_PROGRESS_ITEMS: readonly {
  readonly id: string;
  readonly label: string;
  readonly offsetMs: number;
  readonly durationMs: number;
}[] = [
  { id: 'geo', label: 'Loading Building Geometry', offsetMs: 4200, durationMs: 950 },
  { id: 'sen', label: 'Loading Sensors', offsetMs: 4320, durationMs: 900 },
  { id: 'units', label: 'Loading Emergency Units', offsetMs: 4440, durationMs: 980 },
  { id: 'twin', label: 'Loading Digital Twin', offsetMs: 4550, durationMs: 920 },
  { id: 'qnx', label: 'Synchronizing QNX Systems', offsetMs: 4650, durationMs: 950 },
  { id: 'mis', label: 'Preparing Mission', offsetMs: 4780, durationMs: 920 }
];

export const BOOT_STATUS_CARDS: readonly {
  readonly id: string;
  readonly system: string;
  readonly status: string;
}[] = [
  { id: 'db', system: 'Building Database', status: 'ONLINE' },
  { id: 'sen', system: 'Sensor Network', status: 'ONLINE' },
  { id: 'team', system: 'Emergency Teams', status: 'READY' },
  { id: 'mesh', system: 'Radio Mesh', status: 'CONNECTED' },
  { id: 'twin', system: 'Digital Twin', status: 'SYNCED' },
  { id: 'ipc', system: 'QNX IPC', status: 'ACTIVE' },
  { id: 'hm', system: 'Health Monitor', status: 'NORMAL' },
  { id: 'fm', system: 'Fault Manager', status: 'ACTIVE' }
];

export function evaluateBootTimeline(elapsedMs: number): BootTimelineSnapshot {
  const t = Math.max(0, elapsedMs);

  let stage: BootStageNumber = 1;
  if (t >= 8300) stage = 7;
  else if (t >= 7100) stage = 6;
  else if (t >= 5800) stage = 5;
  else if (t >= 4300) stage = 4;
  else if (t >= 3200) stage = 3;
  else if (t >= 1100) stage = 2;

  const showStage1Header = t >= 450;
  const terminalLinesVisible =
    t < 1100
      ? 0
      : Math.min(
          BOOT_TERMINAL_LINES.length,
          Math.floor(((t - 1100) / 2000) * BOOT_TERMINAL_LINES.length) + 1
        );

  const loadingBarsPct = BOOT_PROGRESS_ITEMS.map((item) => {
    if (t <= item.offsetMs) return 0;
    return Math.min(100, Math.round(((t - item.offsetMs) / item.durationMs) * 100));
  });

  const statusCardsVisible =
    t < 5800
      ? 0
      : Math.min(
          BOOT_STATUS_CARDS.length,
          Math.floor(((t - 5800) / 1150) * BOOT_STATUS_CARDS.length) + 1
        );

  const authGranted = t >= 7650;
  const completed = t >= BOOT_TOTAL_DURATION_MS;

  return {
    elapsedMs: t,
    stage,
    showStage1Header,
    terminalLinesVisible,
    loadingBarsPct,
    statusCardsVisible,
    authGranted,
    completed
  };
}
