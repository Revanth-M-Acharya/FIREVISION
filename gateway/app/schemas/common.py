"""Common typed API envelopes and standardized error schemas."""

from __future__ import annotations

from datetime import datetime
from typing import Generic, TypeVar

from pydantic import BaseModel, Field

T = TypeVar("T")


class ErrorDetail(BaseModel):
    """Structured field-level or contextual error entry."""

    field: str = Field(description="Location or field path responsible for the error.")
    reason: str = Field(description="Human-readable diagnostic explanation.")


class ErrorEnvelope(BaseModel):
    """Uniform machine- and operator-readable error payload across all HTTP errors."""

    code: str = Field(description="Standardized machine-readable error code.")
    message: str = Field(description="Summary error message.")
    details: list[ErrorDetail] = Field(
        default_factory=list,
        description="Optional structured field/validation errors.",
    )
    request_id: str = Field(description="Per-request correlation identifier.")
    timestamp_utc: datetime = Field(description="UTC timestamp when the error was produced.")


class ApiResponse(BaseModel, Generic[T]):
    """Generic typed API response wrapper carrying correlation metadata."""

    ok: bool = Field(default=True, description="Indicates successful request processing.")
    data: T = Field(description="Strongly typed endpoint payload.")
    request_id: str = Field(description="Per-request correlation identifier.")
    timestamp_utc: datetime = Field(description="UTC timestamp when the response was constructed.")
