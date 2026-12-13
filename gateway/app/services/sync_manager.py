"""Single-source-of-truth Digital Twin Synchronization Engine (Phase 9.4)."""

from __future__ import annotations

import json
from datetime import UTC, datetime

from app.core.errors import BadRequestGatewayError
from app.schemas.domain import DigitalTwinSnapshot
from app.schemas.sync import (
    ClockSyncResponse,
    ConflictCheckRequest,
    ConflictResolutionResult,
    ConsistencyReport,
    SnapshotDeltaPacket,
    SyncStateSummary,
    SyncVersionVector,
)
from app.schemas.system import ServiceHealthItem, ServiceState
from app.services.simulation_store import (
    TwinStateService,
    compute_snapshot_integrity_digest,
)

_SYNC_DOMAINS: tuple[str, ...] = (
    "building",
    "sensors",
    "fires",
    "smoke",
    "heatCells",
    "gasClouds",
    "occupants",
    "firefighters",
    "routes",
    "missions",
    "assignments",
    "recommendations",
    "timeline",
    "metrics",
    "versions",
    "feedStatus",
)


def make_snapshot_id(snapshot: DigitalTwinSnapshot) -> str:
    """Derive deterministic unique snapshot ID from incident, version, tick, and digest."""
    short_digest = snapshot.checksumFnv1a[:8]
    return (
        f"snap-{snapshot.incidentId}-v{snapshot.versions.snapshotVersion}"
        f"-t{snapshot.tick}-{short_digest}"
    )


class SynchronizationManagerService:
    """Computes snapshot IDs, minimal domain deltas, clock sync, and conflict resolution.

    Holds ZERO duplicated world/building state; all reads inspect TwinStateService directly.
    """

    def __init__(self, *, twin_service: TwinStateService) -> None:
        self._twin = twin_service
        self._state: ServiceState = "registered"
        self._sync_epoch = 1
        self._deltas_computed = 0
        self._conflicts_detected = 0
        self._validations_run = 0
        self._validation_failures = 0

    @property
    def service_name(self) -> str:
        return "twin_sync"

    @property
    def is_critical(self) -> bool:
        return True

    async def start(self) -> None:
        self._sync_epoch = 1
        self._state = "running"

    async def stop(self) -> None:
        self._state = "stopped"

    def health_status(self) -> ServiceHealthItem:
        snap = self._twin.latest_snapshot()
        return ServiceHealthItem(
            name=self.service_name,
            state=self._state,
            critical=self.is_critical,
            detail=(
                f"SSOT={make_snapshot_id(snap)}, deltas={self._deltas_computed}, "
                f"conflicts={self._conflicts_detected}"
            ),
        )

    def get_version_vector(self) -> SyncVersionVector:
        snap = self._twin.latest_snapshot()
        replay = self._twin.get_replay_state()
        return SyncVersionVector(
            syncEpoch=self._sync_epoch,
            snapshotId=make_snapshot_id(snap),
            tick=snap.tick,
            timestampMs=snap.timestampMs,
            contractVersion=snap.versions.contractVersion,
            snapshotVersion=snap.versions.snapshotVersion,
            bsmVersion=snap.versions.bsmVersion,
            graphVersion=snap.versions.graphVersion,
            missionVersion=snap.versions.missionVersion,
            checksumFnv1a=snap.checksumFnv1a,
            replayMode=replay.replayMode,
        )

    def compute_delta(
        self,
        *,
        from_tick: int,
        to_tick: int | None = None,
    ) -> SnapshotDeltaPacket:
        target_snap = (
            self._twin.latest_snapshot()
            if to_tick is None
            else self._twin.snapshot_by_tick(to_tick)
        )
        base_snap = self._twin.snapshot_by_tick(from_tick)

        if target_snap.tick < base_snap.tick and not self._twin.get_replay_state().replayMode:
            raise BadRequestGatewayError(
                f"Cannot compute forward delta backwards ({from_tick} -> {target_snap.tick}) "
                "outside Replay Mode"
            )

        base_dump = base_snap.model_dump(mode="json")
        target_dump = target_snap.model_dump(mode="json")

        changed_domains: list[str] = []
        unchanged_domains: list[str] = []
        patch: dict[str, object] = {}

        for key in _SYNC_DOMAINS:
            if base_dump.get(key) != target_dump.get(key):
                changed_domains.append(key)
                patch[key] = target_dump[key]
            else:
                unchanged_domains.append(key)

        full_bytes = len(json.dumps(target_dump, separators=(",", ":")).encode("utf-8"))
        patch_bytes = len(json.dumps(patch, separators=(",", ":")).encode("utf-8"))
        savings = max(0.0, 1.0 - (patch_bytes / full_bytes)) if full_bytes > 0 else 0.0
        self._deltas_computed += 1

        return SnapshotDeltaPacket(
            fromSnapshotId=make_snapshot_id(base_snap),
            toSnapshotId=make_snapshot_id(target_snap),
            fromTick=base_snap.tick,
            toTick=target_snap.tick,
            fromVersion=base_snap.versions.snapshotVersion,
            toVersion=target_snap.versions.snapshotVersion,
            timestampMs=target_snap.timestampMs,
            replayMode=self._twin.get_replay_state().replayMode,
            changedDomains=changed_domains,
            unchangedDomains=unchanged_domains,
            patch=patch,
            targetChecksumFnv1a=target_snap.checksumFnv1a,
            sizeSavingsRatio=round(savings, 4),
        )

    def sync_clock(self, *, client_send_ms: int | None = None) -> ClockSyncResponse:
        now = datetime.now(tz=UTC)
        server_ms = int(now.timestamp() * 1000)
        offset = server_ms - client_send_ms if client_send_ms is not None else 0
        replay = self._twin.get_replay_state()
        snap = self._twin.latest_snapshot()
        return ClockSyncResponse(
            serverUtcMs=server_ms,
            serverUtcIso=now,
            clientSendMs=client_send_ms,
            estimatedOffsetMs=offset,
            replayMode=replay.replayMode,
            replayPlaying=replay.playing,
            replayTick=replay.currentTick,
            replayTimestampMs=snap.timestampMs,
            playbackSpeed=replay.playbackSpeed,
        )

    def validate_consistency(self, *, tick: int | None = None) -> ConsistencyReport:
        self._validations_run += 1
        snap = self._twin.latest_snapshot() if tick is None else self._twin.snapshot_by_tick(tick)
        violations: list[str] = []

        expected_digest = compute_snapshot_integrity_digest(
            incident_id=snap.incidentId,
            tick=snap.tick,
            timestamp_ms=snap.timestampMs,
            versions=snap.versions,
            mission_count=len(snap.missions),
            fire_count=len(snap.fires),
            occupant_count=len(snap.occupants),
            responder_count=len(snap.firefighters),
        )
        checksum_ok = snap.checksumFnv1a == expected_digest
        if not checksum_ok:
            violations.append(
                f"Checksum mismatch: expected {expected_digest}, got {snap.checksumFnv1a}"
            )

        ts_monotonic = True
        ver_monotonic = True
        if snap.tick > 0:
            prev = self._twin.snapshot_by_tick(snap.tick - 1)
            if snap.timestampMs < prev.timestampMs:
                ts_monotonic = False
                violations.append(
                    f"Timestamp regression {snap.timestampMs} < prev {prev.timestampMs}"
                )
            if (
                snap.versions.snapshotVersion <= prev.versions.snapshotVersion
                or snap.versions.bsmVersion < prev.versions.bsmVersion
                or snap.versions.graphVersion < prev.versions.graphVersion
            ):
                ver_monotonic = False
                violations.append("Version vector failed monotonic progression vs previous tick")

        metrics_ok = (
            snap.metrics.victimCount == len(snap.occupants)
            and snap.metrics.responderCount == len(snap.firefighters)
            and snap.metrics.missionCount == len(snap.missions)
        )
        if not metrics_ok:
            violations.append("PerformanceMetrics entity counts diverge from snapshot collections")

        replay = self._twin.get_replay_state()
        replay_ok = 0 <= replay.currentTick < replay.totalTicks
        if not replay_ok:
            violations.append(f"Replay tick {replay.currentTick} out of bounds")

        checks = [checksum_ok, ts_monotonic, ver_monotonic, metrics_ok, replay_ok]
        passed = sum(1 for c in checks if c)
        failed = len(checks) - passed
        if failed > 0:
            self._validation_failures += 1

        return ConsistencyReport(
            valid=failed == 0,
            snapshotId=make_snapshot_id(snap),
            tick=snap.tick,
            version=snap.versions.snapshotVersion,
            checksumVerified=checksum_ok,
            timestampMonotonic=ts_monotonic,
            versionsMonotonic=ver_monotonic,
            metricsAligned=metrics_ok,
            replayAligned=replay_ok,
            checksPassed=passed,
            checksFailed=failed,
            violations=violations,
        )

    def resolve_conflict(self, req: ConflictCheckRequest) -> ConflictResolutionResult:
        auth = self._twin.latest_snapshot()
        auth_id = make_snapshot_id(auth)
        auth_ver = auth.versions.snapshotVersion

        in_sync = req.clientSnapshotId == auth_id and (
            req.expectedVersion is None or req.expectedVersion == auth_ver
        )
        if in_sync:
            return ConflictResolutionResult(
                conflict=False,
                strategy="in_sync",
                authoritativeSnapshotId=auth_id,
                authoritativeVersion=auth_ver,
                authoritativeTick=auth.tick,
                reason="Client state matches authoritative backend snapshot.",
                delta=None,
            )

        self._conflicts_detected += 1
        if (
            req.clientTick is not None
            and 0 <= req.clientTick <= auth.tick
            and auth.tick - req.clientTick <= 20
        ):
            delta = self.compute_delta(from_tick=req.clientTick, to_tick=auth.tick)
            return ConflictResolutionResult(
                conflict=True,
                strategy="delta_catchup",
                authoritativeSnapshotId=auth_id,
                authoritativeVersion=auth_ver,
                authoritativeTick=auth.tick,
                reason=(
                    f"Client behind authoritative v{auth_ver} "
                    f"(tick {req.clientTick} -> {auth.tick}); delta patch provided."
                ),
                delta=delta,
            )

        return ConflictResolutionResult(
            conflict=True,
            strategy="full_resync_required",
            authoritativeSnapshotId=auth_id,
            authoritativeVersion=auth_ver,
            authoritativeTick=auth.tick,
            reason=(
                f"Client snapshot '{req.clientSnapshotId}' diverged from authoritative "
                f"'{auth_id}'; full snapshot resync required."
            ),
            delta=None,
        )

    def get_summary(self) -> SyncStateSummary:
        auth = self._twin.latest_snapshot()
        return SyncStateSummary(
            currentSnapshotId=make_snapshot_id(auth),
            currentVersion=auth.versions.snapshotVersion,
            currentTick=auth.tick,
            replayMode=self._twin.get_replay_state().replayMode,
            totalDeltasComputed=self._deltas_computed,
            conflictsDetected=self._conflicts_detected,
            consistencyValidationsRun=self._validations_run,
            consistencyFailures=self._validation_failures,
        )
