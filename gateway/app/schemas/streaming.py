"""Pydantic v2 contracts for FastAPI WebSocket streaming topics, control, and metrics."""

from __future__ import annotations

from datetime import datetime
from typing import Literal

from pydantic import BaseModel, Field

StreamTopic = Literal[
    "snapshot",
    "sync_delta",
    "sensor",
    "heat_map",
    "smoke",
    "fire",
    "robot",
    "firefighter",
    "victim",
    "telemetry",
    "timeline",
    "alerts",
]

ALL_STREAM_TOPICS: tuple[StreamTopic, ...] = (
    "snapshot",
    "sync_delta",
    "sensor",
    "heat_map",
    "smoke",
    "fire",
    "robot",
    "firefighter",
    "victim",
    "telemetry",
    "timeline",
    "alerts",
)


class StreamFrame(BaseModel):
    """Outbound multiplexed streaming packet with sequence ID & optional compression."""

    kind: Literal["data", "heartbeat", "ack", "error"] = "data"
    seq: int = Field(ge=0)
    topic: str
    tick: int = Field(ge=0)
    timestampUtc: datetime
    compressed: bool = False
    encoding: Literal["json", "gzip+base64"] = "json"
    payload: object


class ClientStreamCommand(BaseModel):
    """Inbound WebSocket control message from Digital Twin clients."""

    action: Literal["subscribe", "unsubscribe", "pong", "recover", "ping"]
    topics: list[StreamTopic] = Field(default_factory=list)
    last_seq: int | None = Field(default=None, ge=0)


class StreamingMetricsResponse(BaseModel):
    """Real-time WebSocket streaming telemetry, backpressure, and compression stats."""

    activeConnections: int = Field(ge=0)
    totalConnectionsAccepted: int = Field(ge=0)
    totalConnectionsClosed: int = Field(ge=0)
    messagesPublished: int = Field(ge=0)
    messagesDelivered: int = Field(ge=0)
    messagesDroppedBackpressure: int = Field(ge=0)
    bytesUncompressed: int = Field(ge=0)
    bytesTransmitted: int = Field(ge=0)
    compressionSavingsRatio: float = Field(ge=0.0, le=1.0)
    heartbeatsSent: int = Field(ge=0)
    heartbeatTimeouts: int = Field(ge=0)
    reconnectRecoveries: int = Field(ge=0)
    replayBufferSize: int = Field(ge=0)
    perTopicPublished: dict[str, int] = Field(default_factory=dict)
