"""Standardized exception types and global HTTP error handlers."""

from __future__ import annotations

from datetime import UTC, datetime
from enum import StrEnum

from fastapi import FastAPI, Request, status
from fastapi.exceptions import RequestValidationError
from fastapi.responses import JSONResponse
from starlette.exceptions import HTTPException as StarletteHTTPException

from app.core.logging import get_logger, request_id_ctx
from app.schemas.common import ErrorDetail, ErrorEnvelope

_LOGGER = get_logger("errors")


class ErrorCode(StrEnum):
    """Machine-readable standardized error codes exposed by the Gateway."""

    CONFIGURATION_ERROR = "CONFIGURATION_ERROR"
    BAD_REQUEST = "BAD_REQUEST"
    CONFLICT = "CONFLICT"
    VALIDATION_ERROR = "VALIDATION_ERROR"
    NOT_FOUND = "NOT_FOUND"
    SERVICE_UNAVAILABLE = "SERVICE_UNAVAILABLE"
    HTTP_ERROR = "HTTP_ERROR"
    INTERNAL_ERROR = "INTERNAL_ERROR"


class GatewayError(Exception):
    """Base exception for deterministic HTTP error envelopes."""

    def __init__(
        self,
        message: str,
        *,
        code: ErrorCode = ErrorCode.INTERNAL_ERROR,
        status_code: int = status.HTTP_500_INTERNAL_SERVER_ERROR,
        details: list[ErrorDetail] | None = None,
    ) -> None:
        super().__init__(message)
        self.message = message
        self.code = code
        self.status_code = status_code
        self.details = details or []


class ConfigurationError(GatewayError):
    """Raised when configuration cannot be validated or applied."""

    def __init__(self, message: str, details: list[ErrorDetail] | None = None) -> None:
        super().__init__(
            message,
            code=ErrorCode.CONFIGURATION_ERROR,
            status_code=status.HTTP_500_INTERNAL_SERVER_ERROR,
            details=details,
        )


class ServiceUnavailableError(GatewayError):
    """Raised when an internal or upstream dependency is not ready."""

    def __init__(self, message: str, details: list[ErrorDetail] | None = None) -> None:
        super().__init__(
            message,
            code=ErrorCode.SERVICE_UNAVAILABLE,
            status_code=status.HTTP_503_SERVICE_UNAVAILABLE,
            details=details,
        )


class ResourceNotFoundError(GatewayError):
    """Raised when a requested resource identifier does not exist."""

    def __init__(self, message: str, details: list[ErrorDetail] | None = None) -> None:
        super().__init__(
            message,
            code=ErrorCode.NOT_FOUND,
            status_code=status.HTTP_404_NOT_FOUND,
            details=details,
        )


class ConflictGatewayError(GatewayError):
    """Raised when a requested state transition conflicts with current mode or lock."""

    def __init__(self, message: str, details: list[ErrorDetail] | None = None) -> None:
        super().__init__(
            message,
            code=ErrorCode.CONFLICT,
            status_code=status.HTTP_409_CONFLICT,
            details=details,
        )


class BadRequestGatewayError(GatewayError):
    """Raised when client parameters violate business domain constraints."""

    def __init__(self, message: str, details: list[ErrorDetail] | None = None) -> None:
        super().__init__(
            message,
            code=ErrorCode.BAD_REQUEST,
            status_code=status.HTTP_400_BAD_REQUEST,
            details=details,
        )


def _build_envelope(
    *,
    code: str,
    message: str,
    details: list[ErrorDetail] | None = None,
) -> dict[str, object]:
    envelope = ErrorEnvelope(
        code=code,
        message=message,
        details=details or [],
        request_id=request_id_ctx.get(),
        timestamp_utc=datetime.now(tz=UTC),
    )
    return envelope.model_dump(mode="json")


def register_exception_handlers(app: FastAPI) -> None:
    """Attach standardized JSON error handlers for all HTTP & unexpected failures."""

    @app.exception_handler(GatewayError)
    async def handle_gateway_error(_request: Request, exc: GatewayError) -> JSONResponse:
        return JSONResponse(
            status_code=exc.status_code,
            content=_build_envelope(code=exc.code.value, message=exc.message, details=exc.details),
        )

    @app.exception_handler(RequestValidationError)
    async def handle_validation_error(
        _request: Request, exc: RequestValidationError
    ) -> JSONResponse:
        details = [
            ErrorDetail(
                field=".".join(str(part) for part in err.get("loc", ())),
                reason=str(err.get("msg", "Invalid input")),
            )
            for err in exc.errors()
        ]
        return JSONResponse(
            status_code=status.HTTP_422_UNPROCESSABLE_ENTITY,
            content=_build_envelope(
                code=ErrorCode.VALIDATION_ERROR.value,
                message="Request validation failed",
                details=details,
            ),
        )

    @app.exception_handler(StarletteHTTPException)
    async def handle_http_exception(_request: Request, exc: StarletteHTTPException) -> JSONResponse:
        code = (
            ErrorCode.NOT_FOUND.value
            if exc.status_code == status.HTTP_404_NOT_FOUND
            else ErrorCode.HTTP_ERROR.value
        )
        return JSONResponse(
            status_code=exc.status_code,
            content=_build_envelope(code=code, message=str(exc.detail)),
        )

    @app.exception_handler(Exception)
    async def handle_unhandled_exception(_request: Request, exc: Exception) -> JSONResponse:
        _LOGGER.exception("Unhandled gateway exception: %s", exc)
        return JSONResponse(
            status_code=status.HTTP_500_INTERNAL_SERVER_ERROR,
            content=_build_envelope(
                code=ErrorCode.INTERNAL_ERROR.value,
                message="Internal gateway error",
            ),
        )
