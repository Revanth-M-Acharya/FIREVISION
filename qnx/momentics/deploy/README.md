# FireVision Deployment Automation (`qnx/momentics/deploy/`)

One-click 7-stage deployment pipeline (`Build -> Upload -> Deploy -> Launch -> Attach Debugger -> Collect Logs -> Return Status`) implemented in [`deploy.sh`](deploy.sh):

| Mode | Command / Launcher | Behavior |
|---|---|---|
| **Local** | `./qnx/momentics/deploy/deploy.sh --mode local --verify-smoke` (`Deploy_Local_Smoke.launch`) | Builds `Host` preset, stages all `5` service binaries + `config/development.conf` in `build/deploy-stage/local`, executes CTest service integration smoke verification, collects logs, and emits `build/deploy-logs/local/status.json`. |
| **QEMU** | `./qnx/momentics/deploy/deploy.sh --mode qemu` (`Deploy_QEMU_QNX.launch`) | Builds `QNX aarch64` (`or --arch x86_64`), checks `qconn` (`$QNX_TARGET_HOST:8000`), uploads via `scp` (`$QNX_SSH_TARGET`), launches services in dependency order with `1s` delays, and collects target logs. |
| **Remote Hardware** | `./qnx/momentics/deploy/deploy.sh --mode hardware` (`Deploy_Remote_Hardware_QNX.launch`) | Same 7-stage pipeline targeting physical board IP via `$QNX_TARGET_HOST` / `$QNX_SSH_TARGET`. |
| **Network** | `./qnx/momentics/deploy/deploy.sh --mode network` (`Deploy_Network_QNX.launch`) | Same 7-stage pipeline across LAN/subnet QNX deployments with optional `--attach <Service>`. |
