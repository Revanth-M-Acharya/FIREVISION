"""Phase 9.9 End-to-End Integration & Architecture Cycle Audit Tests."""

from __future__ import annotations

import ast
from collections import defaultdict
from pathlib import Path

from fastapi.testclient import TestClient

GATEWAY_APP_DIR = Path(__file__).resolve().parents[1] / "app"


def test_gateway_has_no_circular_module_dependencies() -> None:
    """AST static dependency audit ensuring zero circular imports inside gateway/app."""
    py_files = sorted(GATEWAY_APP_DIR.rglob("*.py"))
    graph: dict[str, set[str]] = defaultdict(set)

    def mod_name(path: Path) -> str:
        rel = path.relative_to(GATEWAY_APP_DIR.parent).with_suffix("")
        parts = list(rel.parts)
        if parts[-1] == "__init__":
            parts = parts[:-1]
        return ".".join(parts)

    known_modules = {mod_name(p) for p in py_files}
    for path in py_files:
        src_mod = mod_name(path)
        tree = ast.parse(path.read_text(encoding="utf-8"), filename=str(path))
        for node in ast.walk(tree):
            if isinstance(node, ast.ImportFrom) and node.module and node.module.startswith("app"):
                target = node.module
                if target in known_modules and target != src_mod:
                    graph[src_mod].add(target)

    visiting: set[str] = set()
    visited: set[str] = set()
    cycles: list[str] = []

    def dfs(node: str, trail: list[str]) -> None:
        if node in visiting:
            cycles.append(" -> ".join([*trail, node]))
            return
        if node in visited:
            return
        visiting.add(node)
        for nxt in graph.get(node, ()):
            dfs(nxt, [*trail, node])
        visiting.remove(node)
        visited.add(node)

    for m in sorted(known_modules):
        dfs(m, [])

    assert cycles == [], f"Circular imports detected inside gateway/app: {cycles}"


def test_full_phase9_system_integration_flow(client: TestClient) -> None:
    """Exercise Configuration -> REST -> Simulation -> WS -> Sync -> Replay -> QNX -> Monitoring."""
    # 1. Configuration profile inspection
    cfg = client.get("/api/v1/configuration/full")
    assert cfg.status_code == 200
    assert cfg.json()["data"]["profile"] == "testing"

    # 2. Facility + Entity REST endpoints
    assert client.get("/api/v1/facility/summary").json()["data"]["roomCount"] >= 20
    assert client.put("/api/v1/camera", json={"preset": "DroneView"}).status_code == 200

    # 3. Connect WebSocket stream, step simulation, ingest QNX burst, verify real-time push
    with client.websocket_connect(
        "/api/v1/ws/stream?topics=snapshot,sync_delta,sensor&compress=false"
    ) as ws:
        init_msg = ws.receive_json()
        assert init_msg["topic"] == "snapshot"
        base_tick = init_msg["tick"]

        step = client.post("/api/v1/simulation/step", json={"steps": 2})
        assert step.status_code == 200
        assert step.json()["data"]["currentTick"] == base_tick + 2

        qnx_sim = client.post("/api/v1/qnx/mock/simulate")
        assert qnx_sim.status_code == 200

        seen_topics: set[str] = set()
        for _ in range(6):
            pkt = ws.receive_json()
            seen_topics.add(str(pkt["topic"]))
            if {"snapshot", "sync_delta", "sensor"}.issubset(seen_topics):
                break
        assert {"snapshot", "sync_delta", "sensor"}.issubset(seen_topics)

    # 4. Sync validation & delta check
    val = client.get("/api/v1/sync/validate")
    assert val.status_code == 200
    assert val.json()["data"]["valid"] is True

    # 5. Replay seek + reset check
    seek = client.post("/api/v1/replay/control", json={"action": "seek", "tick": 5})
    assert seek.status_code == 200
    assert client.get("/api/v1/sync/clock").json()["data"]["replayTick"] == 5
    assert client.post("/api/v1/replay/control", json={"action": "reset"}).status_code == 200

    # 6. Monitoring dashboard, counters & diagnostics
    client.post(
        "/api/v1/monitoring/fps",
        json={"fps": 60.0, "frameTimeMs": 16.67, "clientId": "e2e-integration"},
    )
    dash = client.get("/api/v1/monitoring/dashboard")
    assert dash.status_code == 200
    d_data = dash.json()["data"]
    assert d_data["status"] == "healthy"
    assert d_data["apiTiming"]["totalRequests"] >= 8
    assert d_data["wsTiming"]["publishSamples"] >= 3
    assert d_data["fpsTelemetry"]["latestFps"] == 60.0

    diag = client.get("/api/v1/monitoring/diagnostics")
    assert diag.status_code == 200
    assert diag.json()["data"]["overallStatus"] == "healthy"
