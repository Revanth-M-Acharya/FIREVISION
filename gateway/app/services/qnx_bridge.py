"""Managed QNX Gateway Bridge service supporting Mock & Real IPC modes (Phase 9.5)."""

from __future__ import annotations

import time
from collections import deque
from datetime import UTC, datetime

from pydantic import BaseModel, Field

from app.core.config import GatewaySettings, QnxBridgeMode, QnxProtocolKind
from app.core.errors import ServiceUnavailableError
from app.core.logging import get_logger
from app.qnx.protocol import (
    JsonIpcProtocolCodec,
    NormalizedTwinEvent,
    QnxCommandEnvelope,
    QnxIpcMessage,
    compute_ipc_checksum,
)
from app.qnx.translator import QnxEventTranslator
from app.qnx.transport import (
    IQnxIpcTransport,
    MockQnxIpcTransport,
    TcpQnxBridgeTransport,
)
from app.schemas.domain import RobotStateUpdateRequest
from app.schemas.streaming import StreamTopic
from app.schemas.system import ServiceHealthItem, ServiceState
from app.services.simulation_store import TwinStateService
from app.services.ws_manager import StreamHubService

_LOGGER = get_logger("services.qnx_gateway")


class QnxBridgeLogEntry(BaseModel):
    timestampUtc: datetime
    direction: str
    msgType: str
    topic: str | None = None
    status: str
    detail: str


class QnxBridgeStatusResponse(BaseModel):
    mode: QnxBridgeMode
    protocol: QnxProtocolKind
    endpoint: str
    connected: bool
    nonSafetyCriticalBoundary: bool = True
    messagesReceived: int = Field(ge=0)
    messagesPublished: int = Field(ge=0)
    translationErrors: int = Field(ge=0)
    modeSwitches: int = Field(ge=0)
    recentLogsCount: int = Field(ge=0)


class QnxModeSwitchRequest(BaseModel):
    mode: QnxBridgeMode
    protocol: QnxProtocolKind | None = None
    endpoint: str | None = Field(default=None, min_length=1)


class QnxPublishResult(BaseModel):
    sent: bool
    mode: QnxBridgeMode
    protocol: QnxProtocolKind
    endpoint: str
    sequence: int
    checksum: str


class QnxGatewayBridgeService:
    """Translates, normalizes, publishes, and receives QNX IPC events cleanly."""

    def __init__(
        self,
        *,
        settings: GatewaySettings,
        twin_service: TwinStateService,
        stream_hub: StreamHubService,
    ) -> None:
        self._settings = settings
        self._twin = twin_service
        self._hub = stream_hub
        self._state: ServiceState = "registered"

        self._mode: QnxBridgeMode = settings.qnx_mode
        self._protocol: QnxProtocolKind = settings.qnx_protocol
        self._endpoint: str = settings.qnx_endpoint
        self._codec = JsonIpcProtocolCodec(self._protocol)
        self._translator = QnxEventTranslator()
        self._transport: IQnxIpcTransport = self._create_transport(
            mode=self._mode,
            protocol=self._protocol,
            endpoint=self._endpoint,
        )

        self._seq = 0
        self._received = 0
        self._published = 0
        self._translation_errors = 0
        self._mode_switches = 0
        self._logs: deque[QnxBridgeLogEntry] = deque(maxlen=100)

    def _create_transport(
        self,
        *,
        mode: QnxBridgeMode,
        protocol: QnxProtocolKind,
        endpoint: str,
    ) -> IQnxIpcTransport:
        self._codec = JsonIpcProtocolCodec(protocol)
        if mode == "mock":
            return MockQnxIpcTransport(endpoint=endpoint, codec=self._codec)
        return TcpQnxBridgeTransport(endpoint=endpoint, codec=self._codec)

    @property
    def service_name(self) -> str:
        return "qnx_gateway"

    @property
    def is_critical(self) -> bool:
        # Gateway stays online in mock/fallback even if physical QNX node is absent
        return False

    async def start(self) -> None:
        self._state = "running"
        try:
            await self._transport.open()
            self._record_log(
                direction="internal",
                msg_type="BRIDGE_START",
                status="ok",
                detail=f"Opened {self._mode} transport on {self._endpoint}",
            )
        except ServiceUnavailableError as exc:
            self._record_log(
                direction="internal",
                msg_type="BRIDGE_START",
                status="degraded",
                detail=str(exc),
            )
            _LOGGER.warning("QNX transport unavailable on startup: %s", exc)

    async def stop(self) -> None:
        await self._transport.close()
        self._state = "stopped"

    def health_status(self) -> ServiceHealthItem:
        st: ServiceState = "running" if self._transport.is_open else "degraded"
        if self._state == "stopped":
            st = "stopped"
        return ServiceHealthItem(
            name=self.service_name,
            state=st,
            critical=self.is_critical,
            detail=(
                f"mode={self._mode} ({self._protocol}) connected={self._transport.is_open}, "
                f"rx={self._received}, tx={self._published}"
            ),
        )

    def _record_log(
        self,
        *,
        direction: str,
        msg_type: str,
        status: str,
        detail: str,
        topic: str | None = None,
    ) -> None:
        self._logs.append(
            QnxBridgeLogEntry(
                timestampUtc=datetime.now(tz=UTC),
                direction=direction,
                msgType=msg_type,
                topic=topic,
                status=status,
                detail=detail,
            )
        )

    def get_status(self) -> QnxBridgeStatusResponse:
        return QnxBridgeStatusResponse(
            mode=self._mode,
            protocol=self._protocol,
            endpoint=self._endpoint,
            connected=self._transport.is_open,
            messagesReceived=self._received,
            messagesPublished=self._published,
            translationErrors=self._translation_errors,
            modeSwitches=self._mode_switches,
            recentLogsCount=len(self._logs),
        )

    def list_logs(self, *, limit: int = 50) -> list[QnxBridgeLogEntry]:
        items = list(self._logs)
        return items[-limit:]

    async def switch_mode(self, req: QnxModeSwitchRequest) -> QnxBridgeStatusResponse:
        new_proto: QnxProtocolKind = req.protocol or (
            "mock_in_memory" if req.mode == "mock" else "tcp_qconn_bridge"
        )
        new_endpoint = req.endpoint or (
            "mock://qnx/dev/name/firevision_bus" if req.mode == "mock" else "tcp://127.0.0.1:9100"
        )

        await self._transport.close()
        self._mode = req.mode
        self._protocol = new_proto
        self._endpoint = new_endpoint
        self._transport = self._create_transport(
            mode=self._mode,
            protocol=self._protocol,
            endpoint=self._endpoint,
        )
        await self._transport.open()
        self._mode_switches += 1
        self._record_log(
            direction="internal",
            msg_type="MODE_SWITCH",
            status="ok",
            detail=f"Switched to mode={self._mode}, protocol={self._protocol}, ep={self._endpoint}",
        )
        return self.get_status()

    async def ingest_message(self, msg: QnxIpcMessage) -> NormalizedTwinEvent:
        """Validate, translate, normalize, and publish an inbound QNX IPC packet."""
        # Re-verify wire framing & checksum via configured codec
        wire = self._codec.encode(msg)
        verified = self._codec.decode(wire)
        try:
            current_tick = self._twin.latest_snapshot().tick
            event = self._translator.translate(verified, current_tick=current_tick)
        except Exception as exc:
            self._translation_errors += 1
            self._record_log(
                direction="rx",
                msg_type=msg.msgType,
                status="error",
                detail=str(exc),
            )
            raise

        self._received += 1
        published_payload = self._apply_non_safety_normalization(event)

        topic_cast: StreamTopic = event.targetTopic
        await self._hub.publish_topic(
            topic_cast,
            published_payload,
            tick=event.tick,
        )
        self._record_log(
            direction="rx",
            msg_type=event.rawMsgType,
            topic=event.targetTopic,
            status="ok",
            detail=f"Normalized event {event.eventId} published to WS topic '{event.targetTopic}'",
        )
        return event

    def _apply_non_safety_normalization(self, event: NormalizedTwinEvent) -> list[object]:
        if event.targetTopic == "sensor":
            sensor_id = int(str(event.normalizedPayload["id"]))
            val = float(str(event.normalizedPayload.get("value", 0.0)))
            unit = str(event.normalizedPayload.get("unit", "C"))
            self._twin.update_sensor_reading(sensor_id, value=val, unit=unit)
            return [s.model_dump(mode="json") for s in self._twin.list_sensors()]

        if event.targetTopic == "robot":
            robot_id = int(str(event.normalizedPayload["id"]))
            estop_raw = event.normalizedPayload.get("estopEngaged")
            if isinstance(estop_raw, bool):
                self._twin.update_robot(
                    robot_id,
                    RobotStateUpdateRequest(estopEngaged=estop_raw),
                )
            return [r.model_dump(mode="json") for r in self._twin.list_robots()]

        return [event.normalizedPayload]

    async def publish_command(self, cmd: QnxCommandEnvelope) -> QnxPublishResult:
        """Encode and send a non-safety-critical envelope across the active QNX transport."""
        self._seq += 1
        snap = self._twin.latest_snapshot()
        msg = QnxIpcMessage(
            msgType=cmd.msgType,
            channel="/dev/name/local/firevision_cmd",
            sequence=self._seq,
            senderService="firevision-gateway",
            sourcePid=9001,
            timestampNs=int(time.time() * 1_000_000_000),
            bsmVersion=snap.versions.bsmVersion,
            payload={
                "targetService": cmd.targetService,
                "correlationId": cmd.correlationId,
                "nonSafetyCritical": True,
                **cmd.payload,
            },
        )
        checksum = compute_ipc_checksum(msg)
        msg = msg.model_copy(update={"checksum": checksum})
        await self._transport.send(msg)
        self._published += 1
        self._record_log(
            direction="tx",
            msg_type=msg.msgType,
            status="ok",
            detail=f"Sent cmd seq={self._seq} target={cmd.targetService} mode={self._mode}",
        )
        return QnxPublishResult(
            sent=True,
            mode=self._mode,
            protocol=self._protocol,
            endpoint=self._endpoint,
            sequence=self._seq,
            checksum=checksum,
        )

    async def simulate_mock_burst(self) -> list[NormalizedTwinEvent]:
        """Inject and drain synthetic QNX sensor & robot packets in mock mode."""
        if not isinstance(self._transport, MockQnxIpcTransport):
            raise ServiceUnavailableError("Mock simulation burst requires gateway mode='mock'")
        if not self._transport.is_open:
            await self._transport.open()

        now_ns = int(time.time() * 1_000_000_000)
        self._seq += 1
        sensor_pkt = QnxIpcMessage(
            msgType="QNX_EVT_SENSOR_READ",
            sequence=self._seq,
            senderService="qnx-sensor-fusion",
            timestampNs=now_ns,
            bsmVersion=5,
            payload={"sensor_id": 1002, "value": 642.15, "unit": "K"},
        )
        self._seq += 1
        robot_pkt = QnxIpcMessage(
            msgType="QNX_EVT_ROBOT_STATUS",
            sequence=self._seq,
            senderService="qnx-robotics-proxy",
            timestampNs=now_ns,
            bsmVersion=5,
            payload={"robot_id": 4, "estop": False, "temp_k": 310.15},
        )
        self._transport.push_mock_inbound(sensor_pkt)
        self._transport.push_mock_inbound(robot_pkt)

        processed: list[NormalizedTwinEvent] = []
        while True:
            nxt = await self._transport.receive()
            if nxt is None:
                break
            processed.append(await self.ingest_message(nxt))
        return processed

    async def poll_transport_once(self) -> list[NormalizedTwinEvent]:
        """Drain any pending inbound packets from active Mock or Real TCP QNX transport."""
        processed: list[NormalizedTwinEvent] = []
        for _ in range(16):
            nxt = await self._transport.receive()
            if nxt is None:
                break
            processed.append(await self.ingest_message(nxt))
        return processed
