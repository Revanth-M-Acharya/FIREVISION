"""Tests for Phase 9.3 WebSocket streaming, topics, compression, recovery & backpressure."""

from __future__ import annotations

import asyncio
import base64
import gzip
import json
from typing import cast

from app.core.config import load_settings
from app.main import create_app
from app.schemas.streaming import ALL_STREAM_TOPICS
from app.services.ws_manager import StreamHubService
from fastapi.testclient import TestClient


def _decode_frame(raw_text: str) -> tuple[dict[str, object], object]:
    frame = cast(dict[str, object], json.loads(raw_text))
    if frame.get("compressed") and frame.get("encoding") == "gzip+base64":
        raw_b64 = str(frame["payload"])
        unzipped = gzip.decompress(base64.b64decode(raw_b64))
        return frame, json.loads(unzipped.decode("utf-8"))
    return frame, frame.get("payload")


def test_supported_topics_and_initial_compressed_snapshot_push(client: TestClient) -> None:
    topics_resp = client.get("/api/v1/stream/topics")
    assert topics_resp.status_code == 200
    assert set(topics_resp.json()["data"]) == set(ALL_STREAM_TOPICS)

    with client.websocket_connect("/api/v1/ws/stream?topics=snapshot&compress=true") as ws:
        raw_msg = ws.receive_text()
        frame, payload = _decode_frame(raw_msg)
        assert frame["kind"] == "data"
        assert frame["topic"] == "snapshot"
        assert frame["compressed"] is True
        assert frame["encoding"] == "gzip+base64"
        assert isinstance(payload, dict)
        assert payload["tick"] == 12

        ws.send_text(json.dumps({"action": "ping"}))
        ack_msg = ws.receive_text()
        ack_frame, ack_payload = _decode_frame(ack_msg)
        assert ack_frame["kind"] == "ack"
        assert ack_payload == {"pong": True}


def test_broadcast_all_topics_and_single_topic_socket(client: TestClient) -> None:
    with client.websocket_connect("/api/v1/ws/topics/fire?compress=false") as ws_fire:
        step = client.post("/api/v1/simulation/step", json={"steps": 1})
        assert step.status_code == 200

        received_ticks: list[int] = []
        for _ in range(3):
            msg = ws_fire.receive_text()
            frame, payload = _decode_frame(msg)
            if frame["topic"] == "fire":
                assert isinstance(payload, list)
                received_ticks.append(cast(int, frame["tick"]))
                break
        assert received_ticks == [13]

    metrics = client.get("/api/v1/stream/metrics").json()["data"]
    assert metrics["messagesPublished"] >= 11
    for topic in ALL_STREAM_TOPICS:
        assert metrics["perTopicPublished"][topic] >= 1


def test_connection_recovery_replays_missed_frames_after_disconnect(client: TestClient) -> None:
    with client.websocket_connect("/api/v1/ws/stream?topics=fire,sensor&compress=false") as ws1:
        ws1.send_text(json.dumps({"action": "ping"}))
        first_ack, _ = _decode_frame(ws1.receive_text())
        last_seq = cast(int, first_ack["seq"])

    # Simulate 2 dropped simulation updates while client is offline
    client.post("/api/v1/simulation/step", json={"steps": 1})
    client.post("/api/v1/simulation/step", json={"steps": 1})

    with client.websocket_connect(
        f"/api/v1/ws/stream?topics=fire&compress=false&last_seq={last_seq}"
    ) as ws2:
        recovered_frames: list[int] = []
        for _ in range(2):
            frame, _ = _decode_frame(ws2.receive_text())
            assert frame["topic"] == "fire"
            assert cast(int, frame["seq"]) > last_seq
            recovered_frames.append(cast(int, frame["tick"]))
        assert recovered_frames == [13, 14]

    metrics = client.get("/api/v1/stream/metrics").json()["data"]
    assert metrics["reconnectRecoveries"] >= 1


def test_stress_broadcast_backpressure_drops_stale_frames_cleanly() -> None:
    app = create_app(load_settings(env="testing"))
    with TestClient(app) as c:
        hub = cast(StreamHubService, app.state.stream_hub)
        # Open slow client with tiny max_queue=2 and burst 40 updates
        with c.websocket_connect("/api/v1/ws/stream?topics=sensor&max_queue=2"):
            for _ in range(25):
                asyncio.run(hub.publish_topic("sensor", [{"stress": True}], tick=12))

        metrics = c.get("/api/v1/stream/metrics").json()["data"]
        assert metrics["messagesPublished"] >= 25
        assert metrics["messagesDroppedBackpressure"] >= 1
        assert metrics["compressionSavingsRatio"] >= 0.0
