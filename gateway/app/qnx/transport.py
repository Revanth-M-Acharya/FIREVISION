"""QNX IPC transport abstraction supporting isolated Mock mode and Real TCP bridge mode."""

from __future__ import annotations

import asyncio
import contextlib
from collections import deque
from typing import Protocol, runtime_checkable
from urllib.parse import urlparse

from app.core.errors import ServiceUnavailableError
from app.qnx.protocol import IQnxProtocolCodec, JsonIpcProtocolCodec, QnxIpcMessage


@runtime_checkable
class IQnxIpcTransport(Protocol):
    """Mirror of C++ interfaces::IIPCChannel for Python FastAPI Gateway."""

    @property
    def mode(self) -> str: ...

    @property
    def endpoint(self) -> str: ...

    @property
    def is_open(self) -> bool: ...

    async def open(self) -> None: ...

    async def close(self) -> None: ...

    async def send(self, message: QnxIpcMessage) -> None: ...

    async def receive(self) -> QnxIpcMessage | None: ...


class MockQnxIpcTransport:
    """In-memory mock IPC channel for zero-hardware testing & deterministic demos."""

    def __init__(
        self,
        *,
        endpoint: str = "mock://qnx/dev/name/firevision_bus",
        codec: IQnxProtocolCodec | None = None,
    ) -> None:
        self._endpoint = endpoint
        self._codec: IQnxProtocolCodec = codec or JsonIpcProtocolCodec("mock_in_memory")
        self._open = False
        self._outbound_log: deque[bytes] = deque(maxlen=128)
        self._inbound_queue: deque[bytes] = deque(maxlen=128)

    @property
    def mode(self) -> str:
        return "mock"

    @property
    def endpoint(self) -> str:
        return self._endpoint

    @property
    def is_open(self) -> bool:
        return self._open

    async def open(self) -> None:
        self._open = True

    async def close(self) -> None:
        self._open = False

    async def send(self, message: QnxIpcMessage) -> None:
        if not self._open:
            raise ServiceUnavailableError("Mock QNX IPC transport is closed")
        wire = self._codec.encode(message)
        self._outbound_log.append(wire)

    def push_mock_inbound(self, message: QnxIpcMessage) -> None:
        """Inject raw wire-encoded QNX packet into mock RX ring buffer."""
        self._inbound_queue.append(self._codec.encode(message))

    async def receive(self) -> QnxIpcMessage | None:
        if not self._open or not self._inbound_queue:
            return None
        raw = self._inbound_queue.popleft()
        return self._codec.decode(raw)

    def outbound_count(self) -> int:
        return len(self._outbound_log)


class TcpQnxBridgeTransport:
    """Real-mode TCP socket IPC bridge targeting QNX QConn/gateway socket daemon."""

    def __init__(
        self,
        *,
        endpoint: str,
        codec: IQnxProtocolCodec | None = None,
        connect_timeout_s: float = 1.5,
    ) -> None:
        self._endpoint = endpoint
        self._codec: IQnxProtocolCodec = codec or JsonIpcProtocolCodec("tcp_qconn_bridge")
        self._connect_timeout_s = connect_timeout_s
        self._reader: asyncio.StreamReader | None = None
        self._writer: asyncio.StreamWriter | None = None
        self._open = False

    @property
    def mode(self) -> str:
        return "real"

    @property
    def endpoint(self) -> str:
        return self._endpoint

    @property
    def is_open(self) -> bool:
        return self._open and self._writer is not None and not self._writer.is_closing()

    def _parse_host_port(self) -> tuple[str, int]:
        parsed = urlparse(self._endpoint)
        host = parsed.hostname or "127.0.0.1"
        port = parsed.port or 9100
        return host, port

    async def open(self) -> None:
        host, port = self._parse_host_port()
        try:
            reader, writer = await asyncio.wait_for(
                asyncio.open_connection(host, port),
                timeout=self._connect_timeout_s,
            )
        except OSError as exc:
            self._open = False
            raise ServiceUnavailableError(
                f"Real QNX IPC endpoint unreachable at {host}:{port}: {exc}"
            ) from exc
        except TimeoutError as exc:
            self._open = False
            raise ServiceUnavailableError(
                f"Timed out connecting to real QNX IPC endpoint {host}:{port}"
            ) from exc
        self._reader = reader
        self._writer = writer
        self._open = True

    async def close(self) -> None:
        self._open = False
        if self._writer is not None:
            self._writer.close()
            with contextlib.suppress(Exception):
                await self._writer.wait_closed()
        self._reader = None
        self._writer = None

    async def send(self, message: QnxIpcMessage) -> None:
        if not self.is_open or self._writer is None:
            raise ServiceUnavailableError("Real QNX IPC TCP socket is not open")
        self._writer.write(self._codec.encode(message))
        await self._writer.drain()

    async def receive(self) -> QnxIpcMessage | None:
        if not self.is_open or self._reader is None:
            return None
        try:
            line = await asyncio.wait_for(self._reader.readline(), timeout=0.5)
        except TimeoutError:
            return None
        if not line:
            await self.close()
            return None
        return self._codec.decode(line)
