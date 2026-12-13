"""QNX Gateway middleware REST endpoints (Mock/Real switching, ingest, publish & logs)."""

from __future__ import annotations

from fastapi import APIRouter, Depends, Query

from app.api.v1._helpers import COMMON_ERROR_RESPONSES, ok_response
from app.dependencies.container import get_qnx_bridge, get_request_id
from app.qnx.protocol import NormalizedTwinEvent, QnxCommandEnvelope, QnxIpcMessage
from app.schemas.common import ApiResponse
from app.services.qnx_bridge import (
    QnxBridgeLogEntry,
    QnxBridgeStatusResponse,
    QnxGatewayBridgeService,
    QnxModeSwitchRequest,
    QnxPublishResult,
)

qnx_router = APIRouter(prefix="/qnx", tags=["QNX Gateway"])


@qnx_router.get(
    "/status",
    response_model=ApiResponse[QnxBridgeStatusResponse],
    responses=COMMON_ERROR_RESPONSES,
    summary="Get QNX Gateway Mode, Protocol & Transport Status",
)
async def get_qnx_status(
    qnx: QnxGatewayBridgeService = Depends(get_qnx_bridge),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[QnxBridgeStatusResponse]:
    return ok_response(qnx.get_status(), request_id)


@qnx_router.post(
    "/mode",
    response_model=ApiResponse[QnxBridgeStatusResponse],
    responses=COMMON_ERROR_RESPONSES,
    summary="Switch QNX Gateway Between Mock and Real IPC Modes",
)
async def switch_qnx_mode(
    req: QnxModeSwitchRequest,
    qnx: QnxGatewayBridgeService = Depends(get_qnx_bridge),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[QnxBridgeStatusResponse]:
    return ok_response(await qnx.switch_mode(req), request_id)


@qnx_router.post(
    "/ingest",
    response_model=ApiResponse[NormalizedTwinEvent],
    responses=COMMON_ERROR_RESPONSES,
    summary="Translate, Normalize & Publish Inbound QNX IPC Message",
)
async def ingest_qnx_message(
    msg: QnxIpcMessage,
    qnx: QnxGatewayBridgeService = Depends(get_qnx_bridge),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[NormalizedTwinEvent]:
    return ok_response(await qnx.ingest_message(msg), request_id)


@qnx_router.post(
    "/publish",
    response_model=ApiResponse[QnxPublishResult],
    responses=COMMON_ERROR_RESPONSES,
    summary="Publish Non-Safety-Critical Command Envelope to QNX IPC Channel",
)
async def publish_qnx_command(
    cmd: QnxCommandEnvelope,
    qnx: QnxGatewayBridgeService = Depends(get_qnx_bridge),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[QnxPublishResult]:
    return ok_response(await qnx.publish_command(cmd), request_id)


@qnx_router.post(
    "/mock/simulate",
    response_model=ApiResponse[list[NormalizedTwinEvent]],
    responses=COMMON_ERROR_RESPONSES,
    summary="Simulate QNX IPC Telemetry Burst in Mock Mode",
)
async def simulate_mock_qnx_burst(
    qnx: QnxGatewayBridgeService = Depends(get_qnx_bridge),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[NormalizedTwinEvent]]:
    return ok_response(await qnx.simulate_mock_burst(), request_id)


@qnx_router.post(
    "/poll-once",
    response_model=ApiResponse[list[NormalizedTwinEvent]],
    responses=COMMON_ERROR_RESPONSES,
    summary="Receive Pending Frames From Active Mock or Real QNX IPC Transport",
)
async def poll_qnx_transport_once(
    qnx: QnxGatewayBridgeService = Depends(get_qnx_bridge),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[NormalizedTwinEvent]]:
    return ok_response(await qnx.poll_transport_once(), request_id)


@qnx_router.get(
    "/logs",
    response_model=ApiResponse[list[QnxBridgeLogEntry]],
    responses=COMMON_ERROR_RESPONSES,
    summary="Inspect Recent QNX Gateway Translation & Transport Logs",
)
async def get_qnx_logs(
    limit: int = Query(default=30, ge=1, le=100),
    qnx: QnxGatewayBridgeService = Depends(get_qnx_bridge),
    request_id: str = Depends(get_request_id),
) -> ApiResponse[list[QnxBridgeLogEntry]]:
    return ok_response(qnx.list_logs(limit=limit), request_id)
