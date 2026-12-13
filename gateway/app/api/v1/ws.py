"""FastAPI WebSocket streaming endpoints and streaming observability routes."""

from __future__ import annotations

import json
import uuid
from typing import cast

from fastapi import APIRouter, Depends, Query, WebSocket, WebSocketDisconnect
from pydantic import ValidationError

from app.api.v1._helpers import COMMON_ERROR_RESPONSES, ok_response
from app.dependencies.container import get_request_id, get_stream_hub
from app.schemas.common import ApiResponse
from app.schemas.streaming import (
    ALL_STREAM_TOPICS,
    ClientStreamCommand,
    StreamingMetricsResponse,
    StreamTopic,
)
from app.services.ws_manager import ClientSession, StreamHubService

stream_router = APIRouter(tags=["Streaming"])


def _resolve_topics(raw_topics: str | None) -> set[str]:
    if not raw_topics or raw_topics.strip() == "*":
        return set(ALL_STREAM_TOPICS)
    requested = {item.strip() for item in raw_topics.split(",") if item.strip()}
    valid = requested.intersection(ALL_STREAM_TOPICS)
    return valid if valid else set(ALL_STREAM_TOPICS)


async def _handle_ws_session(
    *,
    websocket: WebSocket,
    hub: StreamHubService,
    topics: set[str],
    compress: bool,
    last_seq: int | None,
    max_queue: int | None,
    client_id: str | None,
) -> None:
    cid = client_id or f"ws-{uuid.uuid4().hex[:10]}"
    session: ClientSession = await hub.connect(
        client_id=cid,
        websocket=websocket,
        topics=topics,
        compress=compress,
        last_seq=last_seq,
        max_queue=max_queue,
    )
    try:
        while True:
            raw_text = await websocket.receive_text()
            hub.mark_pong(cid)
            try:
                cmd = ClientStreamCommand.model_validate(json.loads(raw_text))
            except (json.JSONDecodeError, ValidationError):
                continue

            if cmd.action == "subscribe":
                session.topics.update(cmd.topics)
                hub.send_ack(session, detail={"subscribed": sorted(session.topics)})
            elif cmd.action == "unsubscribe":
                for topic in cmd.topics:
                    session.topics.discard(topic)
                hub.send_ack(session, detail={"subscribed": sorted(session.topics)})
            elif cmd.action == "recover" and cmd.last_seq is not None:
                count = await hub.replay_missed(session, last_seq=cmd.last_seq)
                hub.send_ack(session, detail={"recoveredFrames": count})
            elif cmd.action == "ping":
                hub.send_ack(session, detail={"pong": True})
    except WebSocketDisconnect:
        pass
    finally:
        await hub.disconnect(cid)


@stream_router.websocket("/ws/stream")
async def websocket_multiplexed_stream(
    websocket: WebSocket,
    topics: str | None = Query(default="*"),
    compress: bool = Query(default=True),
    last_seq: int | None = Query(default=None, ge=0),
    max_queue: int | None = Query(default=None, ge=2, le=512),
    client_id: str | None = Query(default=None),
) -> None:
    """Multiplexed real-time WebSocket stream across all FireVision topics."""
    hub = cast(StreamHubService, websocket.app.state.stream_hub)
    await _handle_ws_session(
        websocket=websocket,
        hub=hub,
        topics=_resolve_topics(topics),
        compress=compress,
        last_seq=last_seq,
        max_queue=max_queue,
        client_id=client_id,
    )


@stream_router.websocket("/ws/topics/{topic}")
async def websocket_single_topic_stream(
    websocket: WebSocket,
    topic: StreamTopic,
    compress: bool = Query(default=True),
    last_seq: int | None = Query(default=None, ge=0),
    max_queue: int | None = Query(default=None, ge=2, le=512),
    client_id: str | None = Query(default=None),
) -> None:
    """Dedicated single-topic WebSocket stream endpoint."""
    hub = cast(StreamHubService, websocket.app.state.stream_hub)
    await _handle_ws_session(
        websocket=websocket,
        hub=hub,
        topics={topic},
        compress=compress,
        last_seq=last_seq,
        max_queue=max_queue,
        client_id=client_id,
    )


@stream_router.get(
    "/stream/topics",
    response_model=ApiResponse[list[str]],
    responses=COMMON_ERROR_RESPONSES,
    summary="List Supported WebSocket Topics",
)
async def list_stream_topics(
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[str]]:
    return ok_response(list(ALL_STREAM_TOPICS), request_id)


@stream_router.get(
    "/stream/metrics",
    response_model=ApiResponse[StreamingMetricsResponse],
    responses=COMMON_ERROR_RESPONSES,
    summary="Get Real-Time WebSocket Streaming Metrics",
)
async def get_streaming_metrics(
    hub: StreamHubService = Depends(get_stream_hub),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[StreamingMetricsResponse]:
    return ok_response(hub.get_metrics(), request_id)
