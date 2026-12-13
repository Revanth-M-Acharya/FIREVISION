"""QNX IPC wire protocol schemas, codec abstraction, and message validation."""

from __future__ import annotations

import hashlib
import json
from typing import Literal, Protocol, runtime_checkable

from pydantic import BaseModel, Field, field_validator

QnxMessageType = Literal[
    "QNX_EVT_SENSOR_READ",
    "QNX_EVT_FIRE_CELL",
    "QNX_EVT_RESPONDER_SCBA",
    "QNX_EVT_ROBOT_STATUS",
    "QNX_EVT_TIMELINE_LOG",
    "QNX_EVT_HEARTBEAT",
    "QNX_CMD_SYNC_REQUEST",
    "QNX_CMD_TELEMETRY_MODE",
    "QNX_CMD_ADVISORY_FORWARD",
]


class QnxIpcMessage(BaseModel):
    """Canonical QNX IPC packet modeled after Neutrino MsgSend / channel frames."""

    msgType: QnxMessageType
    channel: str = Field(default="/dev/name/local/firevision", min_length=1)
    sequence: int = Field(ge=0)
    senderService: str = Field(default="qnx-building-state", min_length=1)
    sourcePid: int = Field(default=1024, ge=1)
    timestampNs: int = Field(gt=0)
    bsmVersion: int = Field(default=5, ge=1)
    schemaVersion: str = Field(default="1.0.0")
    payload: dict[str, object]
    checksum: str | None = None

    @field_validator("schemaVersion")
    @classmethod
    def check_major_schema(cls, value: str) -> str:
        major = value.split(".", maxsplit=1)[0]
        if major != "1":
            raise ValueError(f"Unsupported QNX IPC schema major version: {value}")
        return value


class NormalizedTwinEvent(BaseModel):
    """Normalized non-safety-critical Digital Twin event produced from QNX IPC packets."""

    eventId: str
    rawMsgType: QnxMessageType
    targetTopic: Literal["sensor", "fire", "firefighter", "robot", "timeline", "telemetry"]
    tick: int = Field(ge=0)
    timestampMs: int = Field(ge=0)
    sourceService: str
    bsmVersion: int = Field(ge=1)
    normalizedPayload: dict[str, object]
    advisoryOnly: Literal[True] = True


class QnxCommandEnvelope(BaseModel):
    """Outbound non-safety-critical request sent toward the QNX IPC boundary."""

    msgType: Literal[
        "QNX_CMD_SYNC_REQUEST",
        "QNX_CMD_TELEMETRY_MODE",
        "QNX_CMD_ADVISORY_FORWARD",
    ]
    targetService: str = Field(min_length=1)
    correlationId: str = Field(min_length=1)
    payload: dict[str, object] = Field(default_factory=dict)
    nonSafetyCritical: Literal[True] = True


def compute_ipc_checksum(msg: QnxIpcMessage) -> str:
    """Compute deterministic SHA-256 prefix over QNX IPC frame header + payload."""
    canonical = json.dumps(
        {
            "msgType": msg.msgType,
            "channel": msg.channel,
            "sequence": msg.sequence,
            "timestampNs": msg.timestampNs,
            "payload": msg.payload,
        },
        sort_keys=True,
        separators=(",", ":"),
    )
    return hashlib.sha256(canonical.encode("utf-8")).hexdigest()[:16]


@runtime_checkable
class IQnxProtocolCodec(Protocol):
    """Protocol codec interface for framing & validating QNX IPC packets."""

    @property
    def protocol_name(self) -> str: ...

    def encode(self, msg: QnxIpcMessage) -> bytes: ...

    def decode(self, raw: bytes) -> QnxIpcMessage: ...


class JsonIpcProtocolCodec:
    """Newline-delimited JSON QNX bridge codec with checksum validation."""

    def __init__(self, protocol_name: str = "qnx_msg_passing_json") -> None:
        self._protocol_name = protocol_name

    @property
    def protocol_name(self) -> str:
        return self._protocol_name

    def encode(self, msg: QnxIpcMessage) -> bytes:
        prepared = (
            msg
            if msg.checksum is not None
            else msg.model_copy(update={"checksum": compute_ipc_checksum(msg)})
        )
        return (json.dumps(prepared.model_dump(mode="json"), separators=(",", ":")) + "\n").encode(
            "utf-8"
        )

    def decode(self, raw: bytes) -> QnxIpcMessage:
        decoded = json.loads(raw.decode("utf-8").strip())
        msg = QnxIpcMessage.model_validate(decoded)
        if msg.checksum is not None:
            expected = compute_ipc_checksum(msg)
            if msg.checksum != expected:
                raise ValueError(
                    f"QNX IPC checksum mismatch (expected {expected}, got {msg.checksum})"
                )
        return msg
