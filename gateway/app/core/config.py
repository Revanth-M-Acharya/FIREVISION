"""Typed environment-driven configuration loader for FireVision Gateway."""

from __future__ import annotations

from functools import lru_cache
from typing import Literal

from pydantic import Field, field_validator
from pydantic_settings import BaseSettings, SettingsConfigDict

EnvironmentProfile = Literal["development", "testing", "staging", "production"]
LogFormat = Literal["json", "console"]
LogLevel = Literal["DEBUG", "INFO", "WARNING", "ERROR", "CRITICAL"]
QnxBridgeMode = Literal["mock", "real"]
QnxProtocolKind = Literal[
    "mock_in_memory",
    "tcp_qconn_bridge",
    "qnx_msg_passing_json",
    "posix_mq_json",
]


class GatewaySettings(BaseSettings):
    """Runtime settings loaded from environment variables (FIREVISION_*) and optional .env."""

    model_config = SettingsConfigDict(
        env_prefix="FIREVISION_",
        env_file=".env",
        env_file_encoding="utf-8",
        extra="ignore",
        frozen=True,
    )

    env: EnvironmentProfile = Field(
        default="development",
        description="Active deployment profile.",
    )
    gateway_host: str = Field(
        default="127.0.0.1",
        min_length=1,
        description="Bind interface for Uvicorn HTTP server.",
    )
    gateway_port: int = Field(
        default=8000,
        ge=1,
        le=65535,
        description="TCP port for Uvicorn HTTP server.",
    )
    log_level: LogLevel = Field(
        default="INFO",
        description="Minimum severity emitted by gateway loggers.",
    )
    log_format: LogFormat = Field(
        default="json",
        description="Structured JSON logs or human-readable console format.",
    )
    cors_origins: list[str] = Field(
        default_factory=lambda: ["http://127.0.0.1:5173", "http://localhost:5173"],
        description="Allowed browser origins for frontend integration.",
    )
    docs_enabled: bool = Field(
        default=True,
        description="Expose interactive Swagger UI / ReDoc and OpenAPI schema.",
    )
    debug: bool = Field(
        default=False,
        description="Enable FastAPI debug diagnostics (never enable in safety/prod use).",
    )
    api_v1_prefix: str = Field(
        default="/api/v1",
        description="Versioned REST API path prefix.",
    )
    site_name: str = Field(
        default="ASTRAFORGE AMC-01",
        description="Configured industrial complex identifier served in metadata.",
    )
    qnx_mode: QnxBridgeMode = Field(
        default="mock",
        description="QNX gateway transport mode ('mock' loopback or 'real' IPC socket).",
    )
    qnx_protocol: QnxProtocolKind = Field(
        default="mock_in_memory",
        description="Wire framing protocol used by the QNX IPC abstraction.",
    )
    qnx_endpoint: str = Field(
        default="mock://qnx/dev/name/firevision_bus",
        min_length=1,
        description="Target QNX endpoint URI (e.g. tcp://127.0.0.1:9100 or mock://...).",
    )

    @field_validator("api_v1_prefix")
    @classmethod
    def validate_prefix(cls, value: str) -> str:
        """Normalize versioned API prefix to begin with '/' without trailing slash."""
        cleaned = value.strip()
        if not cleaned.startswith("/"):
            cleaned = f"/{cleaned}"
        return cleaned.rstrip("/") or "/api/v1"

    @field_validator("log_level", mode="before")
    @classmethod
    def normalize_log_level(cls, value: object) -> object:
        """Accept case-insensitive log level names from environment variables."""
        if isinstance(value, str):
            return value.strip().upper()
        return value


@lru_cache(maxsize=1)
def get_cached_settings() -> GatewaySettings:
    """Return process-cached settings loaded from environment variables."""
    return GatewaySettings()


def load_settings(**overrides: object) -> GatewaySettings:
    """Construct fresh settings instance with optional explicit overrides (ideal for tests)."""
    if not overrides:
        return GatewaySettings()
    return GatewaySettings.model_validate(overrides)
