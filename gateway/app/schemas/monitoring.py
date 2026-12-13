"""Pydantic v2 contracts for Phase 9.8 Application Monitoring & Health Dashboard."""

from __future__ import annotations

from datetime import datetime
from typing import Literal

from pydantic import BaseModel, Field

from app.schemas.system import ServiceHealthItem


class RouteLatencyItem(BaseModel):
    path: str
    count: int = Field(ge=0)
    errorCount: int = Field(ge=0)
    avgMs: float = Field(ge=0.0)
    p95Ms: float = Field(ge=0.0)
    maxMs: float = Field(ge=0.0)


class ApiTimingSummary(BaseModel):
    totalRequests: int = Field(ge=0)
    errorRequests: int = Field(ge=0)
    errorRateRatio: float = Field(ge=0.0, le=1.0)
    minMs: float = Field(ge=0.0)
    avgMs: float = Field(ge=0.0)
    p50Ms: float = Field(ge=0.0)
    p95Ms: float = Field(ge=0.0)
    maxMs: float = Field(ge=0.0)
    topRoutes: list[RouteLatencyItem] = Field(default_factory=list)


class WebSocketTimingSummary(BaseModel):
    publishSamples: int = Field(ge=0)
    avgPublishMs: float = Field(ge=0.0)
    p95PublishMs: float = Field(ge=0.0)
    maxPublishMs: float = Field(ge=0.0)
    activeConnections: int = Field(ge=0)
    messagesDelivered: int = Field(ge=0)
    messagesDroppedBackpressure: int = Field(ge=0)
    compressionSavingsRatio: float = Field(ge=0.0, le=1.0)


class FpsReportRequest(BaseModel):
    fps: float = Field(gt=0.0, le=500.0)
    frameTimeMs: float = Field(gt=0.0, le=5000.0)
    clientId: str = Field(default="frontend-default", min_length=1, max_length=64)
    activeCamera: str = Field(default="Isometric", min_length=1, max_length=48)


class FpsTelemetrySummary(BaseModel):
    samples: int = Field(ge=0)
    latestFps: float = Field(ge=0.0)
    avgFps: float = Field(ge=0.0)
    minFps: float = Field(ge=0.0)
    maxFps: float = Field(ge=0.0)
    latestFrameTimeMs: float = Field(ge=0.0)
    lastClientId: str | None = None


class SystemResourcesSnapshot(BaseModel):
    platform: str
    pid: int = Field(ge=1)
    rssMemoryMb: float = Field(ge=0.0)
    cpuUserSeconds: float = Field(ge=0.0)
    cpuSystemSeconds: float = Field(ge=0.0)
    cpuProcessPercentEstimate: float = Field(ge=0.0)
    activeThreads: int = Field(ge=1)
    gcGenerationCounts: tuple[int, int, int]


class ApplicationLogRecord(BaseModel):
    timestampUtc: datetime
    level: str
    logger: str
    message: str
    requestId: str


class PerformanceCountersResponse(BaseModel):
    uptimeSeconds: float = Field(ge=0.0)
    apiTiming: ApiTimingSummary
    wsTiming: WebSocketTimingSummary
    fpsTelemetry: FpsTelemetrySummary


class DiagnosticsCheckItem(BaseModel):
    component: str
    status: Literal["pass", "warn", "fail"]
    detail: str


class DiagnosticsResponse(BaseModel):
    overallStatus: Literal["healthy", "degraded", "failing"]
    timestampUtc: datetime
    checks: list[DiagnosticsCheckItem]
    resources: SystemResourcesSnapshot
    services: list[ServiceHealthItem]


class MonitoringDashboardResponse(BaseModel):
    status: Literal["healthy", "degraded"]
    serviceId: str
    environment: str
    configProfile: str
    uptimeSeconds: float = Field(ge=0.0)
    resources: SystemResourcesSnapshot
    apiTiming: ApiTimingSummary
    wsTiming: WebSocketTimingSummary
    fpsTelemetry: FpsTelemetrySummary
    services: list[ServiceHealthItem]
    recentLogsCount: int = Field(ge=0)
