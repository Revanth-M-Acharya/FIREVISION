"""Project metadata, semantic version info, and OpenAPI descriptor constants."""

from __future__ import annotations

import platform
import sys
from dataclasses import dataclass

import fastapi
import pydantic


@dataclass(frozen=True, slots=True)
class ProjectMetadata:
    """Immutable project identification and compatibility descriptor."""

    name: str = "FireVision Visualization & Integration Gateway"
    service_id: str = "firevision-gateway"
    version: str = "0.9.1"
    api_version: str = "v1"
    snapshot_schema_version: str = "1.0.0"
    architecture_role: str = "non-safety-critical-bridge"
    description: str = (
        "Non-safety-critical FastAPI visualization, telemetry, and integration bridge "
        "connecting FireVision Digital Twin clients with QNX Neutrino / simulation services. "
        "Holds zero mission command authority."
    )
    license_name: str = "Apache-2.0"

    @property
    def python_version(self) -> str:
        """Return major.minor.micro Python runtime string."""
        return sys.version.split(" ", maxsplit=1)[0]

    @property
    def fastapi_version(self) -> str:
        """Return installed FastAPI framework version."""
        return fastapi.__version__

    @property
    def pydantic_version(self) -> str:
        """Return installed Pydantic validation version."""
        return pydantic.__version__

    @property
    def platform_summary(self) -> str:
        """Return host OS and machine architecture summary."""
        return f"{platform.system()} {platform.machine()}"


OPENAPI_TAGS_METADATA: list[dict[str, str]] = [
    {
        "name": "System",
        "description": (
            "Health probes, service readiness, version compatibility, and gateway metadata."
        ),
    },
    {"name": "Facility", "description": "Building floors, rooms, zones, egress, and lifts."},
    {"name": "Snapshots", "description": "Immutable Digital Twin snapshots & integrity digests."},
    {"name": "Sensors", "description": "Telemetry sensors across Smoke, Thermal, Gas, and Radar."},
    {"name": "Fire & Hazards", "description": "Active fires, heat cells, smoke plumes, and CO."},
    {"name": "Victims", "description": "Occupant triage buckets, survivability, and locations."},
    {"name": "Robots", "description": "Industrial manufacturing robots and autonomous AGV units."},
    {"name": "Firefighters", "description": "Responder SCBA, physiology, and assignments."},
    {"name": "Camera", "description": "Operator 3D viewport camera preset and target control."},
    {"name": "Replay", "description": "Deterministic timeline playback controls and bookmarks."},
    {"name": "Timeline", "description": "Ordered incident & simulation event ledger."},
    {
        "name": "Simulation",
        "description": "Synthetic simulation runtime stepping and mode control.",
    },
    {"name": "Configuration", "description": "Runtime gateway operational settings & flags."},
    {"name": "Statistics & Metrics", "description": "Operational statistics, latency, and KPIs."},
    {"name": "Streaming", "description": "FastAPI WebSocket topic streams, recovery & metrics."},
    {
        "name": "Synchronization",
        "description": "Single-source-of-truth snapshot IDs, deltas, clocks & consistency.",
    },
    {
        "name": "QNX Gateway",
        "description": "IPC protocol abstraction, mock/real switching & event translation.",
    },
    {
        "name": "Monitoring",
        "description": "Structured logs, CPU/RAM resources, API/WS/FPS timings & diagnostics.",
    },
]
