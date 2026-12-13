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
]
