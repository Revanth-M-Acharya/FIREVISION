import { z } from 'zod';
import type { DigitalTwinSnapshot } from '../types/snapshot';
import { fnv1aHex } from '../utils/fnv1a';

export const SUPPORTED_MAJOR_CONTRACT = 1;

const Point3DSchema = z.object({
  x: z.number(),
  y: z.number(),
  z: z.number()
});

const SnapshotEnvelopeSchema = z.object({
  incidentId: z.string().min(1),
  simulated: z.literal(true),
  sourceMode: z.enum(['MockSimulation', 'FastApiGateway', 'ReplayArchive']),
  tick: z.number().int().nonnegative(),
  timestampMs: z.number().nonnegative(),
  feedAgeMs: z.number().nonnegative(),
  feedStatus: z.enum(['Nominal', 'Stale', 'Degraded', 'Disconnected']),
  versions: z.object({
    contractVersion: z.string().regex(/^\d+\.\d+\.\d+$/),
    bsmVersion: z.number().int().nonnegative(),
    graphVersion: z.number().int().nonnegative(),
    missionVersion: z.number().int().nonnegative(),
    snapshotVersion: z.number().int().nonnegative()
  }),
  building: z.object({
    schemaVersion: z.string(),
    id: z.number(),
    name: z.string(),
    classification: z.string(),
    siteName: z.string(),
    provenanceKind: z.enum(['SyntheticDemo', 'GatewayLive']),
    floors: z.array(z.unknown()).min(1),
    rooms: z.array(z.unknown()),
    zones: z.array(z.unknown()),
    doors: z.array(z.unknown()),
    windows: z.array(z.unknown()),
    corridors: z.array(z.unknown()),
    staircases: z.array(z.unknown()),
    elevators: z.array(z.unknown()),
    exits: z.array(z.unknown())
  }),
  sensors: z.array(z.unknown()),
  fires: z.array(z.object({ id: z.number(), position: Point3DSchema })),
  smoke: z.array(z.unknown()),
  heatCells: z.array(z.unknown()),
  gasClouds: z.array(z.unknown()),
  occupants: z.array(z.unknown()),
  firefighters: z.array(z.unknown()),
  routes: z.array(z.unknown()),
  missions: z.array(z.unknown()),
  assignments: z.array(z.unknown()),
  recommendations: z.array(
    z.object({
      id: z.number(),
      advisoryOnly: z.literal(true)
    })
  ),
  timeline: z.array(z.unknown()),
  metrics: z.object({
    missionGenerationMs: z.number(),
    incrementalReplanMs: z.number(),
    recommendationMs: z.number(),
    victimCount: z.number(),
    responderCount: z.number(),
    missionCount: z.number()
  }),
  checksumFnv1a: z.string().min(8)
});

export interface AdapterResult {
  readonly ok: boolean;
  readonly snapshot?: DigitalTwinSnapshot;
  readonly error?: string;
}

export function computeSnapshotIntegrityDigest(
  snapshot: Omit<DigitalTwinSnapshot, 'checksumFnv1a'>
): string {
  const canonical = JSON.stringify({
    incidentId: snapshot.incidentId,
    tick: snapshot.tick,
    timestampMs: snapshot.timestampMs,
    versions: snapshot.versions,
    missionCount: snapshot.missions.length,
    fireCount: snapshot.fires.length,
    occupantCount: snapshot.occupants.length,
    responderCount: snapshot.firefighters.length
  });
  return fnv1aHex(canonical);
}

export function isContractCompatible(contractVersion: string): boolean {
  const parts = contractVersion.split('.');
  const major = Number(parts[0] ?? NaN);
  return Number.isInteger(major) && major === SUPPORTED_MAJOR_CONTRACT;
}

export function adaptExternalSnapshot(raw: unknown): AdapterResult {
  const parsed = SnapshotEnvelopeSchema.safeParse(raw);
  if (!parsed.success) {
    return {
      ok: false,
      error: `Snapshot schema validation failed: ${parsed.error.issues[0]?.message ?? 'invalid payload'}`
    };
  }
  if (!isContractCompatible(parsed.data.versions.contractVersion)) {
    return {
      ok: false,
      error: `Incompatible snapshot contractVersion: ${parsed.data.versions.contractVersion}`
    };
  }
  const snap = raw as DigitalTwinSnapshot;
  const expectedDigest = computeSnapshotIntegrityDigest(snap);
  if (snap.checksumFnv1a !== expectedDigest) {
    return {
      ok: false,
      error: `Integrity checksum mismatch (expected ${expectedDigest}, got ${snap.checksumFnv1a})`
    };
  }
  return { ok: true, snapshot: snap };
}
