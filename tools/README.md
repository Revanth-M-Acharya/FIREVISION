# Project Tooling (`tools/`)

Reproducible verification and repository-hygiene scripts live here.

- [`verify-phase0.sh`](verify-phase0.sh): Single local verification entrypoint (repository hygiene, secret-pattern scan, Markdown relative-link validation, CMake no-host-fallback check, QNX preset/Momentics XML validation, and live QNX SDP 8.0 build/install when `QNX_HOST`/`QNX_TARGET` are active).
