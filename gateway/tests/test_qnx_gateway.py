"""Tests for Phase 9.5 QNX Gateway (mock/real IPC, protocol, normalization & logs)."""

from __future__ import annotations

import asyncio
import json

import httpx
import pytest
from app.core.config import load_settings
from app.main import create_app
from app.qnx.protocol import (
    IQnxProtocolCodec,
    JsonIpcProtocolCodec,
    QnxIpcMessage,
    compute_ipc_checksum,
)
from app.qnx.transport import (
    IQnxIpcTransport,
    MockQnxIpcTransport,
    TcpQnxBridgeTransport,
)
from fastapi.testclient import TestClient


def test_qnx_protocol_codec_and_interface_contracts() -> None:
    codec = JsonIpcProtocolCodec()
    mock_tx = MockQnxIpcTransport()
    tcp_tx = TcpQnxBridgeTransport(endpoint="tcp://127.0.0.1:9199")

    assert isinstance(codec, IQnxProtocolCodec)
    assert isinstance(mock_tx, IQnxIpcTransport)
    assert isinstance(tcp_tx, IQnxIpcTransport)

    msg = QnxIpcMessage(
        msgType="QNX_EVT_SENSOR_READ",
        sequence=1,
        timestampNs=1765620012_000_000_000,
        payload={"sensor_id": 1001, "value": 81.2, "unit": "%obs"},
    )
    wire = codec.encode(msg)
    decoded = codec.decode(wire)
    assert decoded.checksum == compute_ipc_checksum(msg)

    # Tampered payload fails checksum verification
    tampered = json.loads(wire.decode("utf-8"))
    tampered["payload"]["value"] = 999.0
    with pytest.raises(ValueError, match="checksum mismatch"):
        codec.decode(json.dumps(tampered).encode("utf-8"))


def test_mock_gateway_simulation_normalization_publish_and_logs(client: TestClient) -> None:
    status_resp = client.get("/api/v1/qnx/status")
    assert status_resp.status_code == 200
    st = status_resp.json()["data"]
    assert st["mode"] == "mock"
    assert st["connected"] is True
    assert st["nonSafetyCriticalBoundary"] is True

    # Simulate mock burst (tests Kelvin -> Celsius unit normalization & WS publication)
    sim_resp = client.post("/api/v1/qnx/mock/simulate")
    assert sim_resp.status_code == 200
    events = sim_resp.json()["data"]
    assert len(events) == 2
    assert events[0]["targetTopic"] == "sensor"
    assert events[0]["normalizedPayload"]["unit"] == "C"
    assert events[0]["normalizedPayload"]["value"] == 369.0
    assert events[1]["targetTopic"] == "robot"
    assert events[1]["normalizedPayload"]["estopEngaged"] is False

    # Ingest SCBA responder event checking mbar -> bar conversion & timestamp ns -> ms
    scba_resp = client.post(
        "/api/v1/qnx/ingest",
        json={
            "msgType": "QNX_EVT_RESPONDER_SCBA",
            "sequence": 99,
            "senderService": "qnx-responder-monitor",
            "timestampNs": 1765620020_000_000_000,
            "payload": {"firefighter_id": 1, "scba_mbar": 245000},
        },
    )
    assert scba_resp.status_code == 200
    ev = scba_resp.json()["data"]
    assert ev["targetTopic"] == "firefighter"
    assert ev["timestampMs"] == 1765620020000
    assert ev["normalizedPayload"]["scbaPressureBar"] == 245.0

    # Invalid message type & schema version rejected deterministically
    bad_ver = client.post(
        "/api/v1/qnx/ingest",
        json={
            "msgType": "QNX_EVT_HEARTBEAT",
            "sequence": 1,
            "timestampNs": 1000000,
            "schemaVersion": "2.0.0",
            "payload": {},
        },
    )
    assert bad_ver.status_code == 422

    bad_kind = client.post(
        "/api/v1/qnx/ingest",
        json={
            "msgType": "QNX_CMD_SYNC_REQUEST",
            "sequence": 2,
            "timestampNs": 1000000,
            "payload": {},
        },
    )
    assert bad_kind.status_code == 400

    # Publish non-safety-critical command toward QNX channel
    pub_resp = client.post(
        "/api/v1/qnx/publish",
        json={
            "msgType": "QNX_CMD_ADVISORY_FORWARD",
            "targetService": "qnx-mission-core",
            "correlationId": "corr-001",
            "payload": {"advisoryId": 1},
        },
    )
    assert pub_resp.status_code == 200
    assert pub_resp.json()["data"]["sent"] is True

    logs_resp = client.get("/api/v1/qnx/logs", params={"limit": 10})
    assert logs_resp.status_code == 200
    assert len(logs_resp.json()["data"]) >= 4


@pytest.mark.anyio
async def test_real_tcp_mode_switching_and_ipc_exchange() -> None:
    received_on_server: list[bytes] = []
    codec = JsonIpcProtocolCodec("tcp_qconn_bridge")

    async def handle_qnx_peer(
        reader: asyncio.StreamReader,
        writer: asyncio.StreamWriter,
    ) -> None:
        inbound_reply = codec.encode(
            QnxIpcMessage(
                msgType="QNX_EVT_SENSOR_READ",
                sequence=500,
                senderService="qnx-real-peer",
                timestampNs=1765620050_000_000_000,
                payload={"sensor_id": 1005, "value": 315.15, "unit": "K"},
            )
        )
        writer.write(inbound_reply)
        await writer.drain()
        line = await asyncio.wait_for(reader.readline(), timeout=2.0)
        if line:
            received_on_server.append(line)
        writer.close()

    server = await asyncio.start_server(handle_qnx_peer, "127.0.0.1", 0)
    port = server.sockets[0].getsockname()[1]

    app = create_app(load_settings(env="testing"))
    await app.state.registry.start_all()

    try:
        transport = httpx.ASGITransport(app=app)
        async with httpx.AsyncClient(transport=transport, base_url="http://test") as ac:
            fail_switch = await ac.post(
                "/api/v1/qnx/mode",
                json={"mode": "real", "endpoint": "tcp://127.0.0.1:1"},
            )
            assert fail_switch.status_code == 503
            assert fail_switch.json()["code"] == "SERVICE_UNAVAILABLE"

            ok_switch = await ac.post(
                "/api/v1/qnx/mode",
                json={"mode": "real", "endpoint": f"tcp://127.0.0.1:{port}"},
            )
            assert ok_switch.status_code == 200
            assert ok_switch.json()["data"]["mode"] == "real"
            assert ok_switch.json()["data"]["connected"] is True

            poll_resp = await ac.post("/api/v1/qnx/poll-once")
            assert poll_resp.status_code == 200
            polled = poll_resp.json()["data"]
            assert len(polled) == 1
            assert polled[0]["sourceService"] == "qnx-real-peer"
            assert polled[0]["normalizedPayload"]["value"] == 42.0
            assert polled[0]["normalizedPayload"]["unit"] == "C"

            pub_resp = await ac.post(
                "/api/v1/qnx/publish",
                json={
                    "msgType": "QNX_CMD_TELEMETRY_MODE",
                    "targetService": "qnx-ipc",
                    "correlationId": "real-tx-1",
                    "payload": {"rateHz": 20},
                },
            )
            assert pub_resp.status_code == 200
            await asyncio.sleep(0.05)
            assert len(received_on_server) == 1
            assert b"QNX_CMD_TELEMETRY_MODE" in received_on_server[0]

            back_mock = await ac.post("/api/v1/qnx/mode", json={"mode": "mock"})
            assert back_mock.status_code == 200
            assert back_mock.json()["data"]["mode"] == "mock"
    finally:
        await app.state.registry.stop_all()
        server.close()
        await server.wait_closed()
