# Phase 1 — QNX Core Infrastructure Architecture

**Status:** Phase 1 Implementation (Infrastructure Only — No Operational Logic)  
**Target Platform:** QNX SDP 8.0 / QNX Neutrino RTOS (Native C++17)

## 1. Service Architecture Diagram

```mermaid
flowchart TB
  subgraph Shared["Shared C++17 Libraries (shared/)"]
    Core["shared/core (Status, Result, ServiceLifecycle)"]
    Log["shared/logger (Structured Logger, Console/File Sinks)"]
    Cfg["shared/config (ConfigLoader, ConfigSchema)"]
    Ipc["shared/ipc (QNX Neutrino MsgSend/MsgReceive, Ping/Status/Heartbeat)"]
  end

  subgraph Services["Independent Native QNX Services (qnx/)"]
    CfgSvc["ConfigurationService (qnx/config-service)"]
    LogSvc["LoggerService (qnx/logger)"]
    IpcSvc["IPCService (qnx/ipc-service)"]
    HmSvc["HealthMonitorService (qnx/watchdog)"]
    BsmSvc["BuildingStateService (qnx/building-state)"]
  end

  Shared --> CfgSvc
  Shared --> LogSvc
  Shared --> IpcSvc
  Shared --> HmSvc
  Shared --> BsmSvc
```

## 2. Service Startup & Shutdown Sequence

```mermaid
sequenceDiagram
  participant Main as Service main.cpp
  participant Cfg as shared/config
  participant Log as shared/logger
  participant QNX as QNX Neutrino IPC
  participant Loop as ManagedService Loop

  Main->>Log: log_startup("Initializing <Service>")
  Main->>Cfg: ConfigLoader::load_file + validate(schema)
  Cfg-->>Main: Validated ConfigStore (or fail safely)
  Main->>Log: log_config_loaded(path)
  Main->>QNX: create_qnx_ipc_server() -> name_attach(endpoint)
  Main->>Log: log_ipc_started(endpoint)
  loop Until SIGINT / SIGTERM
    Loop->>QNX: poll_once(MsgReceive -> dispatch -> MsgReply)
    Loop->>Log: periodic log_heartbeat(uptime_ms)
  end
  Main->>QNX: name_detach()
  Main->>Log: log_shutdown("Graceful shutdown complete")
```

## 3. Native QNX IPC Overview

- **Transport:** QNX Neutrino native message passing (`name_attach`, `name_open`, `MsgReceive`, `MsgReply`, `MsgSend`, `name_close`, `name_detach`) implemented in [qnx_ipc_channel.cpp](../../shared/ipc/src/qnx_ipc_channel.cpp) under `#ifdef __QNXNTO__`.
- **No sockets / MQTT / REST / WebSockets:** Those belong outside the QNX core boundary.
- **No silent host fallback:** On non-QNX hosts, `create_qnx_ipc_server()` and `create_qnx_ipc_client()` return `ErrorCode::UnsupportedPlatform`.
- **Phase 1 Message Types:** `Ping`, `Status`, and `Heartbeat` only, with fixed-size bounded structs, magic `0x46564950` (`"FVIP"`), protocol version `1`, correlation IDs, and strict payload-size validation.

## 4. Folder Explanations

- `shared/core/`: Status/error codes, `Result<T>`, PID/uptime tracking, and `ServiceLifecycle`.
- `shared/logger/`: Thread-safe structured logger (`[LEVEL] Service | Event | ts=... | tid=... | msg`) with console and file sinks.
- `shared/config/`: `.conf` and flat JSON parser with schema validation (`config/schema.json`).
- `shared/ipc/`: Bounded IPC message definitions, shared `ServiceMessageDispatcher`, `ManagedService` lifecycle runner, and QNX Neutrino IPC channel.
- `qnx/building-state/`: `BuildingStateService` (empty `BuildingStateModel` infrastructure only).
- `qnx/logger/`: `LoggerService` (structured logging service).
- `qnx/watchdog/`: `HealthMonitorService` (heartbeat tracking and timeout detection; no recovery logic).
- `qnx/config-service/`: `ConfigurationService` (loads, validates, and exposes configuration).
- `qnx/ipc-service/`: `IPCService` (endpoint registration and Ping/Status/Heartbeat infrastructure).
- `config/`: `development.conf`, `production.conf.example`, and `schema.json`.

## 5. Developer Notes

- **Building on QNX SDP 8.0:** Source `qnxsdp-env.sh` and run `cmake --preset qnx-sdp8-aarch64 && cmake --build --preset qnx-sdp8-aarch64`.
- **Host-only unit & smoke tests:** Run `./tools/verify-phase0.sh` (executes `host-only-debug` preset and all CTest suites). Host-only tests use an in-process test double strictly inside `tests/unit/` and do not validate QNX kernel IPC.
