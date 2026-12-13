"""Monitoring service aggregating API/WS timings, FPS, CPU/Memory, logs & diagnostics."""

from __future__ import annotations

import gc
import logging
import os
import platform
import resource
import threading
import time
from collections import defaultdict, deque
from datetime import UTC, datetime
from typing import Literal

from app.core.config import GatewaySettings
from app.core.logging import request_id_ctx
from app.schemas.monitoring import (
    ApiTimingSummary,
    ApplicationLogRecord,
    DiagnosticsCheckItem,
    DiagnosticsResponse,
    FpsReportRequest,
    FpsTelemetrySummary,
    MonitoringDashboardResponse,
    PerformanceCountersResponse,
    RouteLatencyItem,
    SystemResourcesSnapshot,
    WebSocketTimingSummary,
)
from app.schemas.system import ServiceHealthItem, ServiceState
from app.services.base import ServiceRegistry
from app.services.config_service import ConfigurationService
from app.services.ws_manager import StreamHubService


def _percentile(sorted_vals: list[float], pct: float) -> float:
    if not sorted_vals:
        return 0.0
    idx = int(round((len(sorted_vals) - 1) * pct))
    return round(sorted_vals[max(0, min(idx, len(sorted_vals) - 1))], 3)


class _InMemoryStructuredLogHandler(logging.Handler):
    """Thread-safe ring buffer capturing structured firevision logger output."""

    def __init__(self, maxlen: int = 250) -> None:
        super().__init__()
        self._records: deque[ApplicationLogRecord] = deque(maxlen=maxlen)

    def emit(self, record: logging.LogRecord) -> None:
        self._records.append(
            ApplicationLogRecord(
                timestampUtc=datetime.fromtimestamp(record.created, tz=UTC),
                level=record.levelname,
                logger=record.name,
                message=record.getMessage(),
                requestId=request_id_ctx.get(),
            )
        )

    def query(self, *, level: str | None = None, limit: int = 50) -> list[ApplicationLogRecord]:
        items = list(self._records)
        if level:
            target = level.strip().upper()
            items = [item for item in items if item.level == target]
        return items[-limit:]

    def count(self) -> int:
        return len(self._records)


class MonitoringService:
    """Tracks gateway observability metrics, CPU/RAM resources, FPS & log streams."""

    def __init__(
        self,
        *,
        settings: GatewaySettings,
        registry: ServiceRegistry,
        stream_hub: StreamHubService,
        config_service: ConfigurationService,
    ) -> None:
        self._settings = settings
        self._registry = registry
        self._hub = stream_hub
        self._config_service = config_service
        self._state: ServiceState = "registered"
        self._started_monotonic = time.monotonic()
        self._started_cpu = os.times()

        self._api_latencies: deque[float] = deque(maxlen=1000)
        self._route_latencies: dict[str, deque[float]] = defaultdict(lambda: deque(maxlen=250))
        self._route_errors: dict[str, int] = defaultdict(int)
        self._total_api_requests = 0
        self._error_api_requests = 0

        self._ws_latencies: deque[float] = deque(maxlen=1000)

        self._fps_samples: deque[float] = deque(maxlen=250)
        self._latest_fps = 0.0
        self._latest_frame_ms = 0.0
        self._last_fps_client: str | None = None
        self._fps_count = 0

        self._log_handler = _InMemoryStructuredLogHandler(maxlen=250)

    @property
    def service_name(self) -> str:
        return "monitoring"

    @property
    def is_critical(self) -> bool:
        return True

    async def start(self) -> None:
        self._started_monotonic = time.monotonic()
        self._started_cpu = os.times()
        root_logger = logging.getLogger("firevision")
        if self._log_handler not in root_logger.handlers:
            root_logger.addHandler(self._log_handler)
        self._state = "running"

    async def stop(self) -> None:
        root_logger = logging.getLogger("firevision")
        if self._log_handler in root_logger.handlers:
            root_logger.removeHandler(self._log_handler)
        self._state = "stopped"

    def health_status(self) -> ServiceHealthItem:
        return ServiceHealthItem(
            name=self.service_name,
            state=self._state,
            critical=self.is_critical,
            detail=(
                f"api_samples={self._total_api_requests}, "
                f"ws_samples={len(self._ws_latencies)}, logs={self._log_handler.count()}"
            ),
        )

    def record_api_timing(
        self,
        *,
        path: str,
        status_code: int,
        duration_ms: float,
    ) -> None:
        val = max(0.0, duration_ms)
        self._total_api_requests += 1
        self._api_latencies.append(val)
        self._route_latencies[path].append(val)
        if status_code >= 400:
            self._error_api_requests += 1
            self._route_errors[path] += 1

    def record_ws_timing(self, duration_ms: float) -> None:
        self._ws_latencies.append(max(0.0, duration_ms))

    def record_fps(self, req: FpsReportRequest) -> FpsTelemetrySummary:
        self._fps_samples.append(req.fps)
        self._latest_fps = req.fps
        self._latest_frame_ms = req.frameTimeMs
        self._last_fps_client = req.clientId
        self._fps_count += 1
        return self.get_fps_summary()

    def get_api_timing_summary(self) -> ApiTimingSummary:
        sorted_all = sorted(self._api_latencies)
        total = self._total_api_requests
        err_rate = (self._error_api_requests / total) if total > 0 else 0.0

        routes: list[RouteLatencyItem] = []
        for path, samples in sorted(
            self._route_latencies.items(),
            key=lambda kv: len(kv[1]),
            reverse=True,
        )[:10]:
            s_vals = sorted(samples)
            routes.append(
                RouteLatencyItem(
                    path=path,
                    count=len(s_vals),
                    errorCount=self._route_errors[path],
                    avgMs=round(sum(s_vals) / len(s_vals), 3) if s_vals else 0.0,
                    p95Ms=_percentile(s_vals, 0.95),
                    maxMs=round(s_vals[-1], 3) if s_vals else 0.0,
                )
            )

        return ApiTimingSummary(
            totalRequests=total,
            errorRequests=self._error_api_requests,
            errorRateRatio=round(err_rate, 4),
            minMs=round(sorted_all[0], 3) if sorted_all else 0.0,
            avgMs=round(sum(sorted_all) / len(sorted_all), 3) if sorted_all else 0.0,
            p50Ms=_percentile(sorted_all, 0.50),
            p95Ms=_percentile(sorted_all, 0.95),
            maxMs=round(sorted_all[-1], 3) if sorted_all else 0.0,
            topRoutes=routes,
        )

    def get_ws_timing_summary(self) -> WebSocketTimingSummary:
        sorted_ws = sorted(self._ws_latencies)
        hub_metrics = self._hub.get_metrics()
        return WebSocketTimingSummary(
            publishSamples=len(sorted_ws),
            avgPublishMs=round(sum(sorted_ws) / len(sorted_ws), 3) if sorted_ws else 0.0,
            p95PublishMs=_percentile(sorted_ws, 0.95),
            maxPublishMs=round(sorted_ws[-1], 3) if sorted_ws else 0.0,
            activeConnections=hub_metrics.activeConnections,
            messagesDelivered=hub_metrics.messagesDelivered,
            messagesDroppedBackpressure=hub_metrics.messagesDroppedBackpressure,
            compressionSavingsRatio=hub_metrics.compressionSavingsRatio,
        )

    def get_fps_summary(self) -> FpsTelemetrySummary:
        samples = list(self._fps_samples)
        return FpsTelemetrySummary(
            samples=self._fps_count,
            latestFps=round(self._latest_fps, 2),
            avgFps=round(sum(samples) / len(samples), 2) if samples else 0.0,
            minFps=round(min(samples), 2) if samples else 0.0,
            maxFps=round(max(samples), 2) if samples else 0.0,
            latestFrameTimeMs=round(self._latest_frame_ms, 2),
            lastClientId=self._last_fps_client,
        )

    def collect_resources(self) -> SystemResourcesSnapshot:
        usage = resource.getrusage(resource.RUSAGE_SELF)
        # macOS reports ru_maxrss in bytes, Linux in kilobytes
        divisor = 1024 * 1024 if platform.system() == "Darwin" else 1024
        rss_mb = round(usage.ru_maxrss / divisor, 2)

        now_cpu = os.times()
        elapsed_wall = max(0.001, time.monotonic() - self._started_monotonic)
        cpu_user = round(max(0.0, now_cpu.user - self._started_cpu.user), 3)
        cpu_sys = round(max(0.0, now_cpu.system - self._started_cpu.system), 3)
        cpu_pct = round(
            min(100.0 * (os.cpu_count() or 1), ((cpu_user + cpu_sys) / elapsed_wall) * 100.0), 2
        )

        gc_counts = gc.get_count()
        return SystemResourcesSnapshot(
            platform=f"{platform.system()} {platform.machine()}",
            pid=os.getpid(),
            rssMemoryMb=rss_mb,
            cpuUserSeconds=cpu_user,
            cpuSystemSeconds=cpu_sys,
            cpuProcessPercentEstimate=cpu_pct,
            activeThreads=threading.active_count(),
            gcGenerationCounts=(gc_counts[0], gc_counts[1], gc_counts[2]),
        )

    def get_counters(self) -> PerformanceCountersResponse:
        uptime = max(0.0, time.monotonic() - self._started_monotonic)
        return PerformanceCountersResponse(
            uptimeSeconds=round(uptime, 3),
            apiTiming=self.get_api_timing_summary(),
            wsTiming=self.get_ws_timing_summary(),
            fpsTelemetry=self.get_fps_summary(),
        )

    def run_diagnostics(self) -> DiagnosticsResponse:
        services = self._registry.snapshot_health()
        resources = self.collect_resources()
        checks: list[DiagnosticsCheckItem] = []

        crit_down = [s.name for s in services if s.critical and s.state != "running"]
        checks.append(
            DiagnosticsCheckItem(
                component="critical_services",
                status="fail" if crit_down else "pass",
                detail="All critical services running"
                if not crit_down
                else f"Degraded critical services: {', '.join(crit_down)}",
            )
        )
        checks.append(
            DiagnosticsCheckItem(
                component="memory_budget",
                status="pass" if resources.rssMemoryMb < 1024.0 else "warn",
                detail=f"RSS memory={resources.rssMemoryMb} MB",
            )
        )
        api = self.get_api_timing_summary()
        checks.append(
            DiagnosticsCheckItem(
                component="api_latency",
                status="pass" if api.p95Ms < 250.0 else "warn",
                detail=f"p95={api.p95Ms} ms across {api.totalRequests} requests",
            )
        )
        non_crit_warn = [s.name for s in services if not s.critical and s.state != "running"]
        checks.append(
            DiagnosticsCheckItem(
                component="optional_bridges",
                status="warn" if non_crit_warn else "pass",
                detail="All optional bridges connected"
                if not non_crit_warn
                else f"Degraded optional services: {', '.join(non_crit_warn)}",
            )
        )

        overall: Literal["healthy", "degraded", "failing"] = "healthy"
        if any(c.status == "fail" for c in checks):
            overall = "failing"
        elif any(c.status == "warn" for c in checks):
            overall = "degraded"

        return DiagnosticsResponse(
            overallStatus=overall,
            timestampUtc=datetime.now(tz=UTC),
            checks=checks,
            resources=resources,
            services=services,
        )

    def list_logs(self, *, level: str | None = None, limit: int = 50) -> list[ApplicationLogRecord]:
        return self._log_handler.query(level=level, limit=limit)

    def get_dashboard(self) -> MonitoringDashboardResponse:
        services = self._registry.snapshot_health()
        degraded = any(s.critical and s.state != "running" for s in services)
        return MonitoringDashboardResponse(
            status="degraded" if degraded else "healthy",
            serviceId="firevision-gateway",
            environment=self._settings.env,
            configProfile=self._config_service.get_full_config().profile,
            uptimeSeconds=round(max(0.0, time.monotonic() - self._started_monotonic), 3),
            resources=self.collect_resources(),
            apiTiming=self.get_api_timing_summary(),
            wsTiming=self.get_ws_timing_summary(),
            fpsTelemetry=self.get_fps_summary(),
            services=services,
            recentLogsCount=self._log_handler.count(),
        )
