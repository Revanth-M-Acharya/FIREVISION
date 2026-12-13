"""Validation tests for Phase 9.6 Docker, Compose profiles, Nginx, and env templates."""

from __future__ import annotations

from pathlib import Path
from typing import cast

import yaml

ROOT_DIR = Path(__file__).resolve().parents[2]


def test_compose_dev_and_prod_profiles_and_health_ordering() -> None:
    compose_raw = yaml.safe_load((ROOT_DIR / "docker-compose.yml").read_text(encoding="utf-8"))
    services = cast(dict[str, dict[str, object]], compose_raw["services"])

    assert set(services.keys()) == {"gateway-dev", "frontend-dev", "gateway", "reverse-proxy"}
    assert "firevision_net" in compose_raw["networks"]
    assert "firevision_gateway_logs" in compose_raw["volumes"]
    assert "gateway_runtime_secret" in compose_raw["secrets"]

    assert services["gateway"]["profiles"] == ["prod"]
    assert services["reverse-proxy"]["profiles"] == ["prod"]
    assert services["gateway-dev"]["profiles"] == ["dev"]
    assert services["frontend-dev"]["profiles"] == ["dev"]

    assert "healthcheck" in services["gateway"]
    assert "healthcheck" in services["reverse-proxy"]

    proxy_deps = cast(dict[str, dict[str, str]], services["reverse-proxy"]["depends_on"])
    assert proxy_deps["gateway"]["condition"] == "service_healthy"

    dev_fe_deps = cast(dict[str, dict[str, str]], services["frontend-dev"]["depends_on"])
    assert dev_fe_deps["gateway-dev"]["condition"] == "service_healthy"


def test_dockerfiles_nginx_and_sanitized_templates() -> None:
    gw_df = (ROOT_DIR / "gateway" / "Dockerfile").read_text(encoding="utf-8")
    assert "USER firevision" in gw_df
    assert "STOPSIGNAL SIGTERM" in gw_df
    assert "HEALTHCHECK" in gw_df

    fe_df = (ROOT_DIR / "frontend" / "Dockerfile").read_text(encoding="utf-8")
    assert "AS dev" in fe_df
    assert "AS production" in fe_df
    assert "STOPSIGNAL SIGQUIT" in fe_df

    nginx_conf = (ROOT_DIR / "deploy" / "nginx" / "default.conf").read_text(encoding="utf-8")
    assert "location /api/v1/ws/" in nginx_conf
    assert "Upgrade $http_upgrade" in nginx_conf
    assert "proxy_pass http://gateway:8000;" in nginx_conf

    prod_env = (ROOT_DIR / "deploy" / "env" / "production.env.example").read_text(encoding="utf-8")
    assert "FIREVISION_ENV=production" in prod_env
    assert "FIREVISION_DOCS_ENABLED=false" in prod_env
