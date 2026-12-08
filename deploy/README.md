# Deployment & Environment Templates (`deploy/`)

**Phase Status:** Phase 0 boundary only.

## Rules

- Store only sanitized environment templates (e.g., `*.env.example`) with clearly marked placeholders.
- **Never commit** real `.env` files, certificates, private keys, signing keys, QNX license files, or production endpoint credentials.
- Separate configuration profiles for `operational`, `degraded`, and `validation/demo` (`simulator/`) environments.
