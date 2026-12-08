# FireVision Configuration (`config/`)

- `development.conf`: Safe development defaults for Phase 1 QNX core services.
- `production.conf.example`: Template for future production deployments (contains no secrets or site-specific credentials).
- `schema.json`: Canonical schema rules enforced by `firevision::config::ConfigLoader::validate` (`shared/config`).
