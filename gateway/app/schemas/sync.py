"""Pydantic v2 contracts for Phase 9.4 Digital Twin Synchronization Engine."""

from __future__ import annotations

from datetime import datetime
from typing import Literal

from pydantic import BaseModel, Field


class SyncVersionVector(BaseModel):
    """Authoritative monotonic snapshot & sub-model identity vector."""

    authoritativeSource: Literal["twin_state"] = "twin_state"
    syncEpoch: int = Field(ge=1)
    snapshotId: str
    tick: int = Field(ge=0)
    timestampMs: int = Field(ge=0)
    contractVersion: str
    snapshotVersion: int = Field(ge=1)
    bsmVersion: int = Field(ge=1)
    graphVersion: int = Field(ge=1)
    missionVersion: int = Field(ge=1)
    checksumFnv1a: str
    replayMode: bool


class SnapshotDeltaPacket(BaseModel):
    """Minimal domain-level delta from a baseline snapshot to target authoritative state."""

    fromSnapshotId: str
    toSnapshotId: str
    fromTick: int = Field(ge=0)
    toTick: int = Field(ge=0)
    fromVersion: int = Field(ge=1)
    toVersion: int = Field(ge=1)
    timestampMs: int = Field(ge=0)
    replayMode: bool
    changedDomains: list[str]
    unchangedDomains: list[str]
    patch: dict[str, object]
    targetChecksumFnv1a: str
    sizeSavingsRatio: float = Field(ge=0.0, le=1.0)


class ClockSyncResponse(BaseModel):
    """UTC & monotonic clock alignment plus active replay timeline clock."""

    serverUtcMs: int = Field(ge=0)
    serverUtcIso: datetime
    clientSendMs: int | None = None
    estimatedOffsetMs: int
    replayMode: bool
    replayPlaying: bool
    replayTick: int = Field(ge=0)
    replayTimestampMs: int = Field(ge=0)
    playbackSpeed: float = Field(gt=0.0)


class ConflictCheckRequest(BaseModel):
    """Client state check submitted to detect stale versions or split-brain drift."""

    clientSnapshotId: str | None = None
    expectedVersion: int | None = Field(default=None, ge=1)
    clientTick: int | None = Field(default=None, ge=0)


class ConflictResolutionResult(BaseModel):
    """Deterministic resolution directive when client state diverges from backend authority."""

    conflict: bool
    strategy: Literal["in_sync", "delta_catchup", "full_resync_required"]
    authoritativeSnapshotId: str
    authoritativeVersion: int = Field(ge=1)
    authoritativeTick: int = Field(ge=0)
    reason: str
    delta: SnapshotDeltaPacket | None = None


class ConsistencyReport(BaseModel):
    """Comprehensive structural, checksum, temporal, and replay consistency verification."""

    valid: bool
    snapshotId: str
    tick: int = Field(ge=0)
    version: int = Field(ge=1)
    checksumVerified: bool
    timestampMonotonic: bool
    versionsMonotonic: bool
    metricsAligned: bool
    replayAligned: bool
    checksPassed: int = Field(ge=0)
    checksFailed: int = Field(ge=0)
    violations: list[str] = Field(default_factory=list)


class SyncStateSummary(BaseModel):
    """Operational telemetry for SynchronizationManagerService."""

    authoritativeSource: Literal["twin_state"] = "twin_state"
    singleSourceOfTruthEnforced: Literal[True] = True
    currentSnapshotId: str
    currentVersion: int = Field(ge=1)
    currentTick: int = Field(ge=0)
    replayMode: bool
    totalDeltasComputed: int = Field(ge=0)
    conflictsDetected: int = Field(ge=0)
    consistencyValidationsRun: int = Field(ge=0)
    consistencyFailures: int = Field(ge=0)
