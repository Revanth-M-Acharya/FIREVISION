"""Structured JSON and console logging with per-request correlation IDs."""

from __future__ import annotations

import contextvars
import json
import logging
from datetime import UTC, datetime

from app.core.config import GatewaySettings

request_id_ctx: contextvars.ContextVar[str] = contextvars.ContextVar("request_id", default="-")


class StructuredJsonFormatter(logging.Formatter):
    """Format log records as single-line JSON objects suitable for SIEM & log shippers."""

    def __init__(self, *, service_id: str, environment: str) -> None:
        super().__init__()
        self._service_id = service_id
        self._environment = environment

    def format(self, record: logging.LogRecord) -> str:
        payload: dict[str, object] = {
            "timestamp": datetime.now(tz=UTC).isoformat(),
            "level": record.levelname,
            "logger": record.name,
            "message": record.getMessage(),
            "service": self._service_id,
            "env": self._environment,
            "request_id": request_id_ctx.get(),
        }
        if record.exc_info:
            payload["exception"] = self.formatException(record.exc_info)
        return json.dumps(payload, separators=(",", ":"))


class ConsoleFormatter(logging.Formatter):
    """Readable tabular formatter for local terminal development."""

    def format(self, record: logging.LogRecord) -> str:
        ts = datetime.now(tz=UTC).strftime("%Y-%m-%d %H:%M:%S")
        req_id = request_id_ctx.get()
        base = f"{ts} | {record.levelname:<8} | req={req_id} | {record.name}: {record.getMessage()}"
        if record.exc_info:
            return f"{base}\n{self.formatException(record.exc_info)}"
        return base


def configure_logging(settings: GatewaySettings, service_id: str = "firevision-gateway") -> None:
    """Configure root & uvicorn loggers cleanly without duplicating handlers."""
    formatter: logging.Formatter = (
        StructuredJsonFormatter(service_id=service_id, environment=settings.env)
        if settings.log_format == "json"
        else ConsoleFormatter()
    )
    handler = logging.StreamHandler()
    handler.setFormatter(formatter)

    root_logger = logging.getLogger("firevision")
    root_logger.handlers.clear()
    root_logger.addHandler(handler)
    root_logger.setLevel(settings.log_level)
    root_logger.propagate = False


def get_logger(name: str) -> logging.Logger:
    """Return namespaced gateway logger under the 'firevision' root hierarchy."""
    if name.startswith("firevision"):
        return logging.getLogger(name)
    return logging.getLogger(f"firevision.{name}")
