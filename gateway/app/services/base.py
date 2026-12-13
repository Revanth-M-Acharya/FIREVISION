"""Managed service protocol and deterministic startup/shutdown registry."""

from __future__ import annotations

from dataclasses import dataclass
from typing import Protocol, runtime_checkable

from app.core.logging import get_logger
from app.schemas.system import ServiceHealthItem, ServiceState

_LOGGER = get_logger("services.registry")


@runtime_checkable
class ManagedService(Protocol):
    """Lifecycle contract implemented by all FireVision Gateway services."""

    @property
    def service_name(self) -> str: ...

    @property
    def is_critical(self) -> bool: ...

    async def start(self) -> None: ...

    async def stop(self) -> None: ...

    def health_status(self) -> ServiceHealthItem: ...


@dataclass(slots=True)
class _ServiceEntry:
    service: ManagedService
    state: ServiceState = "registered"


class ServiceRegistry:
    """Explicit dependency-free registry controlling deterministic startup & shutdown order."""

    def __init__(self) -> None:
        self._entries: dict[str, _ServiceEntry] = {}
        self._order: list[str] = []

    def register(self, service: ManagedService) -> None:
        """Register a service once; raises ValueError on duplicate names."""
        name = service.service_name
        if name in self._entries:
            raise ValueError(f"Service '{name}' is already registered")
        self._entries[name] = _ServiceEntry(service=service)
        self._order.append(name)
        _LOGGER.info("Registered service: %s (critical=%s)", name, service.is_critical)

    def get(self, name: str) -> ManagedService:
        """Retrieve registered service by name or raise KeyError."""
        return self._entries[name].service

    def list_names(self) -> list[str]:
        """Return registered service names in registration order."""
        return list(self._order)

    async def start_all(self) -> None:
        """Start all registered services sequentially in registration order."""
        for name in self._order:
            entry = self._entries[name]
            await entry.service.start()
            entry.state = "running"
            _LOGGER.info("Started service: %s", name)

    async def stop_all(self) -> None:
        """Stop all registered services cleanly in reverse startup order."""
        for name in reversed(self._order):
            entry = self._entries[name]
            try:
                await entry.service.stop()
            finally:
                entry.state = "stopped"
                _LOGGER.info("Stopped service: %s", name)

    def snapshot_health(self) -> list[ServiceHealthItem]:
        """Collect current health reports from every registered service."""
        items: list[ServiceHealthItem] = []
        for name in self._order:
            entry = self._entries[name]
            item = entry.service.health_status()
            if entry.state == "stopped":
                item = item.model_copy(update={"state": "stopped"})
            items.append(item)
        return items
