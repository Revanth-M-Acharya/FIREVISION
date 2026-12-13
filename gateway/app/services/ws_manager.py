"""WebSocket fan-out hub with topic filtering, gzip compression, heartbeat & backpressure."""

from __future__ import annotations

import asyncio
import base64
import contextlib
import gzip
import json
import time
from collections import deque
from collections.abc import Callable
from dataclasses import dataclass, field
from datetime import UTC, datetime
from typing import Literal

from fastapi import WebSocket

from app.core.logging import get_logger
from app.schemas.streaming import (
    ALL_STREAM_TOPICS,
    StreamFrame,
    StreamingMetricsResponse,
    StreamTopic,
)
from app.schemas.system import ServiceHealthItem, ServiceState
from app.services.simulation_store import TwinStateService
from app.services.sync_manager import SynchronizationManagerService

_LOGGER = get_logger("services.ws_hub")


@dataclass(slots=True)
class ClientSession:
    """Isolated per-connection outbound buffer & subscription state."""

    client_id: str
    websocket: WebSocket
    topics: set[str]
    compress: bool
    queue: asyncio.Queue[str]
    last_pong_monotonic: float = field(default_factory=time.monotonic)
    writer_task: asyncio.Task[None] | None = None


class StreamHubService:
    """Managed WebSocket streaming service pushing zero-polling updates to clients."""

    def __init__(
        self,
        *,
        twin_service: TwinStateService,
        sync_manager: SynchronizationManagerService | None = None,
        heartbeat_interval_s: float = 5.0,
        heartbeat_timeout_s: float = 20.0,
        default_queue_size: int = 32,
        compression_threshold_bytes: int = 512,
        history_capacity: int = 256,
    ) -> None:
        self._twin = twin_service
        self._sync = sync_manager
        self._last_broadcast_tick: int | None = None
        self._timing_callback: Callable[[float], None] | None = None
        self._heartbeat_interval_s = heartbeat_interval_s
        self._heartbeat_timeout_s = heartbeat_timeout_s
        self._default_queue_size = default_queue_size
        self._compression_threshold_bytes = compression_threshold_bytes

        self._state: ServiceState = "registered"
        self._sessions: dict[str, ClientSession] = {}
        self._seq = 0
        self._history: deque[tuple[int, str, int, dict[str, object] | list[object]]] = deque(
            maxlen=history_capacity
        )

        self._total_accepted = 0
        self._total_closed = 0
        self._messages_published = 0
        self._messages_delivered = 0
        self._dropped_backpressure = 0
        self._bytes_uncompressed = 0
        self._bytes_transmitted = 0
        self._heartbeats_sent = 0
        self._heartbeat_timeouts = 0
        self._reconnect_recoveries = 0
        self._per_topic_published: dict[str, int] = {t: 0 for t in ALL_STREAM_TOPICS}

        self._bg_tasks: list[asyncio.Task[None]] = []

    @property
    def service_name(self) -> str:
        return "ws_stream_hub"

    @property
    def is_critical(self) -> bool:
        return True

    async def start(self) -> None:
        self._state = "running"
        self._bg_tasks = [
            asyncio.create_task(self._heartbeat_loop(), name="fv-ws-heartbeat"),
            asyncio.create_task(self._simulation_broadcast_loop(), name="fv-ws-sim-tick"),
        ]

    async def stop(self) -> None:
        self._state = "stopped"
        for task in self._bg_tasks:
            task.cancel()
        for task in self._bg_tasks:
            with contextlib.suppress(asyncio.CancelledError):
                await task
        self._bg_tasks.clear()

        for cid in list(self._sessions.keys()):
            await self.disconnect(cid)

    def set_timing_callback(self, callback: Callable[[float], None]) -> None:
        """Attach optional latency observer for WS publish duration telemetry."""
        self._timing_callback = callback

    def health_status(self) -> ServiceHealthItem:
        return ServiceHealthItem(
            name=self.service_name,
            state=self._state,
            critical=self.is_critical,
            detail=(
                f"{len(self._sessions)} active WS clients, "
                f"{self._messages_delivered} delivered, "
                f"{self._dropped_backpressure} dropped(bp)"
            ),
        )

    def _serialize_frame(
        self,
        *,
        kind: Literal["data", "heartbeat", "ack", "error"],
        seq: int,
        topic: str,
        tick: int,
        payload: object,
        compress: bool,
    ) -> str:
        raw_payload_bytes = json.dumps(payload, separators=(",", ":"), default=str).encode("utf-8")
        uncompressed_len = len(raw_payload_bytes)
        self._bytes_uncompressed += uncompressed_len

        use_gzip = compress and uncompressed_len >= self._compression_threshold_bytes
        if use_gzip:
            gz = gzip.compress(raw_payload_bytes, compresslevel=6)
            wire_payload: object = base64.b64encode(gz).decode("ascii")
            encoding: Literal["json", "gzip+base64"] = "gzip+base64"
        else:
            wire_payload = payload
            encoding = "json"

        envelope = StreamFrame(
            kind=kind,
            seq=seq,
            topic=topic,
            tick=tick,
            timestampUtc=datetime.now(tz=UTC),
            compressed=use_gzip,
            encoding=encoding,
            payload=wire_payload,
        )
        encoded = json.dumps(envelope.model_dump(mode="json"), separators=(",", ":"))
        self._bytes_transmitted += len(encoded.encode("utf-8"))
        return encoded

    def _enqueue_with_backpressure(self, session: ClientSession, encoded_msg: str) -> None:
        if session.queue.full():
            with contextlib.suppress(asyncio.QueueEmpty):
                session.queue.get_nowait()
                self._dropped_backpressure += 1
        try:
            session.queue.put_nowait(encoded_msg)
        except asyncio.QueueFull:
            self._dropped_backpressure += 1

    async def _writer_loop(self, session: ClientSession) -> None:
        try:
            while True:
                msg = await session.queue.get()
                await session.websocket.send_text(msg)
                self._messages_delivered += 1
        except (asyncio.CancelledError, RuntimeError):
            return
        except Exception as exc:
            _LOGGER.debug("WS writer terminated for %s: %s", session.client_id, exc)

    async def connect(
        self,
        *,
        client_id: str,
        websocket: WebSocket,
        topics: set[str] | None = None,
        compress: bool = True,
        last_seq: int | None = None,
        max_queue: int | None = None,
    ) -> ClientSession:
        await websocket.accept()
        queue_cap = max(2, min(max_queue or self._default_queue_size, 512))
        subscribed = topics if topics else set(ALL_STREAM_TOPICS)
        session = ClientSession(
            client_id=client_id,
            websocket=websocket,
            topics=subscribed,
            compress=compress,
            queue=asyncio.Queue(maxsize=queue_cap),
        )
        session.writer_task = asyncio.create_task(
            self._writer_loop(session),
            name=f"fv-ws-writer-{client_id}",
        )
        self._sessions[client_id] = session
        self._total_accepted += 1

        # Replay missed frames if recovering from a disconnect/packet loss
        if last_seq is not None:
            recovered = await self.replay_missed(session, last_seq=last_seq)
            if recovered == 0:
                await self.send_initial_snapshot(session)
        else:
            await self.send_initial_snapshot(session)
        return session

    async def disconnect(self, client_id: str) -> None:
        session = self._sessions.pop(client_id, None)
        if session is None:
            return
        if session.writer_task is not None:
            session.writer_task.cancel()
            with contextlib.suppress(asyncio.CancelledError):
                await session.writer_task
        self._total_closed += 1

    async def send_initial_snapshot(self, session: ClientSession) -> None:
        snap = self._twin.latest_snapshot()
        if "snapshot" in session.topics:
            encoded = self._serialize_frame(
                kind="data",
                seq=self._seq,
                topic="snapshot",
                tick=snap.tick,
                payload=snap.model_dump(mode="json"),
                compress=session.compress,
            )
            self._enqueue_with_backpressure(session, encoded)
        if "robot" in session.topics:
            robots_payload = [r.model_dump(mode="json") for r in self._twin.list_robots()]
            encoded = self._serialize_frame(
                kind="data",
                seq=self._seq,
                topic="robot",
                tick=snap.tick,
                payload=robots_payload,
                compress=session.compress,
            )
            self._enqueue_with_backpressure(session, encoded)

    async def replay_missed(self, session: ClientSession, *, last_seq: int) -> int:
        replayed = 0
        for seq, topic, tick, payload in list(self._history):
            if seq > last_seq and topic in session.topics:
                encoded = self._serialize_frame(
                    kind="data",
                    seq=seq,
                    topic=topic,
                    tick=tick,
                    payload=payload,
                    compress=session.compress,
                )
                self._enqueue_with_backpressure(session, encoded)
                replayed += 1
        if replayed > 0:
            self._reconnect_recoveries += 1
        return replayed

    async def publish_topic(
        self,
        topic: StreamTopic,
        payload: dict[str, object] | list[object],
        *,
        tick: int,
    ) -> int:
        t0 = time.perf_counter()
        self._seq += 1
        seq = self._seq
        self._messages_published += 1
        self._per_topic_published[topic] = self._per_topic_published.get(topic, 0) + 1
        self._history.append((seq, topic, tick, payload))

        for session in list(self._sessions.values()):
            if topic in session.topics:
                encoded = self._serialize_frame(
                    kind="data",
                    seq=seq,
                    topic=topic,
                    tick=tick,
                    payload=payload,
                    compress=session.compress,
                )
                self._enqueue_with_backpressure(session, encoded)
        if self._timing_callback is not None:
            self._timing_callback((time.perf_counter() - t0) * 1000.0)
        return seq

    async def broadcast_all_topics(self) -> None:
        """Fan out synchronized updates across all 11 Phase 9.3 topics."""
        snap = self._twin.latest_snapshot()
        snap_dict: dict[str, object] = snap.model_dump(mode="json")
        robots: list[object] = [r.model_dump(mode="json") for r in self._twin.list_robots()]
        telemetry_payload: dict[str, object] = {
            "statistics": self._twin.get_statistics().model_dump(mode="json"),
            "metrics": self._twin.get_metrics().model_dump(mode="json"),
        }
        alerts_payload: list[object] = [
            rec.model_dump(mode="json")
            for rec in snap.recommendations
            if rec.priority in ("Critical", "ImmediateLifeSafety", "High")
        ]

        topic_payloads: list[tuple[StreamTopic, dict[str, object] | list[object]]] = [
            ("snapshot", snap_dict),
            ("sensor", [s.model_dump(mode="json") for s in snap.sensors]),
            ("heat_map", [h.model_dump(mode="json") for h in snap.heatCells]),
            ("smoke", [sm.model_dump(mode="json") for sm in snap.smoke]),
            ("fire", [f.model_dump(mode="json") for f in snap.fires]),
            ("robot", robots),
            ("firefighter", [ff.model_dump(mode="json") for ff in snap.firefighters]),
            ("victim", [v.model_dump(mode="json") for v in snap.occupants]),
            ("telemetry", telemetry_payload),
            ("timeline", [ev.model_dump(mode="json") for ev in snap.timeline]),
            ("alerts", alerts_payload),
        ]
        for topic, payload in topic_payloads:
            await self.publish_topic(topic, payload, tick=snap.tick)

        if self._sync is not None:
            replay = self._twin.get_replay_state()
            base_tick = (
                self._last_broadcast_tick
                if self._last_broadcast_tick is not None
                else max(0, snap.tick - 1)
            )
            if snap.tick >= base_tick or replay.replayMode:
                delta = self._sync.compute_delta(from_tick=base_tick, to_tick=snap.tick)
                await self.publish_topic(
                    "sync_delta",
                    delta.model_dump(mode="json"),
                    tick=snap.tick,
                )
        self._last_broadcast_tick = snap.tick

    def mark_pong(self, client_id: str) -> None:
        session = self._sessions.get(client_id)
        if session is not None:
            session.last_pong_monotonic = time.monotonic()

    def send_ack(self, session: ClientSession, *, detail: dict[str, object]) -> None:
        encoded = self._serialize_frame(
            kind="ack",
            seq=self._seq,
            topic="control",
            tick=self._twin.latest_snapshot().tick,
            payload=detail,
            compress=False,
        )
        self._enqueue_with_backpressure(session, encoded)

    async def _heartbeat_loop(self) -> None:
        while self._state == "running":
            await asyncio.sleep(self._heartbeat_interval_s)
            now = time.monotonic()
            tick = self._twin.latest_snapshot().tick
            for cid, session in list(self._sessions.items()):
                if now - session.last_pong_monotonic > self._heartbeat_timeout_s:
                    self._heartbeat_timeouts += 1
                    _LOGGER.warning("Heartbeat timeout closing client %s", cid)
                    with contextlib.suppress(Exception):
                        await session.websocket.close(code=1001, reason="heartbeat timeout")
                    await self.disconnect(cid)
                    continue
                hb = self._serialize_frame(
                    kind="heartbeat",
                    seq=self._seq,
                    topic="heartbeat",
                    tick=tick,
                    payload={"clientId": cid, "ts": time.time()},
                    compress=False,
                )
                self._heartbeats_sent += 1
                self._enqueue_with_backpressure(session, hb)

    async def _simulation_broadcast_loop(self) -> None:
        while self._state == "running":
            sim_status = self._twin.get_simulation_status()
            interval_s = 1.0 / max(1.0, sim_status.tickRateHz)
            await asyncio.sleep(interval_s)
            if sim_status.running and len(self._sessions) > 0:
                if sim_status.currentTick >= sim_status.totalTicks - 1:
                    self._twin.reset_simulation()
                else:
                    self._twin.step_simulation(1)
                await self.broadcast_all_topics()

    def get_metrics(self) -> StreamingMetricsResponse:
        ratio = (
            max(0.0, 1.0 - (self._bytes_transmitted / self._bytes_uncompressed))
            if self._bytes_uncompressed > 0
            else 0.0
        )
        return StreamingMetricsResponse(
            activeConnections=len(self._sessions),
            totalConnectionsAccepted=self._total_accepted,
            totalConnectionsClosed=self._total_closed,
            messagesPublished=self._messages_published,
            messagesDelivered=self._messages_delivered,
            messagesDroppedBackpressure=self._dropped_backpressure,
            bytesUncompressed=self._bytes_uncompressed,
            bytesTransmitted=self._bytes_transmitted,
            compressionSavingsRatio=round(ratio, 4),
            heartbeatsSent=self._heartbeats_sent,
            heartbeatTimeouts=self._heartbeat_timeouts,
            reconnectRecoveries=self._reconnect_recoveries,
            replayBufferSize=len(self._history),
            perTopicPublished=dict(self._per_topic_published),
        )
