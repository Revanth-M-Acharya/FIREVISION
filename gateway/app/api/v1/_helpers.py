"""Shared OpenAPI response specs and typed response builder for v1 routes."""

from __future__ import annotations

from datetime import UTC, datetime
from typing import TypeVar

from app.schemas.common import ApiResponse, ErrorEnvelope

T = TypeVar("T")

COMMON_ERROR_RESPONSES: dict[int | str, dict[str, object]] = {
    400: {"model": ErrorEnvelope, "description": "Invalid domain parameter"},
    404: {"model": ErrorEnvelope, "description": "Requested resource not found"},
    409: {"model": ErrorEnvelope, "description": "State transition conflict"},
    422: {"model": ErrorEnvelope, "description": "Request validation error"},
    500: {"model": ErrorEnvelope, "description": "Internal gateway error"},
}


def ok_response(data: T, request_id: str) -> ApiResponse[T]:
    """Wrap any typed domain payload in a uniform ApiResponse envelope."""
    return ApiResponse(
        ok=True,
        data=data,
        request_id=request_id,
        timestamp_utc=datetime.now(tz=UTC),
    )
