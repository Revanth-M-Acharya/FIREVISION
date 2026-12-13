# syntax=docker/dockerfile:1.7

FROM python:3.11-slim AS builder

ENV PYTHONDONTWRITEBYTECODE=1 \
    PYTHONUNBUFFERED=1 \
    PIP_NO_CACHE_DIR=1

WORKDIR /build

COPY requirements.lock .
RUN python -m venv /opt/venv \
    && /opt/venv/bin/pip install --upgrade pip \
    && /opt/venv/bin/pip install --no-deps -r requirements.lock || /opt/venv/bin/pip install -r requirements.lock

FROM python:3.11-slim AS runtime

ENV PYTHONDONTWRITEBYTECODE=1 \
    PYTHONUNBUFFERED=1 \
    PATH="/opt/venv/bin:$PATH"

RUN groupadd --gid 10001 firevision \
    && useradd --uid 10001 --gid firevision --shell /bin/false --create-home firevision \
    && mkdir -p /app /var/log/firevision /var/lib/firevision \
    && chown -R firevision:firevision /app /var/log/firevision /var/lib/firevision

WORKDIR /app

COPY --from=builder /opt/venv /opt/venv
COPY pyproject.toml .
COPY config ./config
COPY app ./app

USER firevision

EXPOSE 8000

STOPSIGNAL SIGTERM

HEALTHCHECK --interval=10s --timeout=3s --start-period=8s --retries=3 \
  CMD ["python", "-c", "import urllib.request; urllib.request.urlopen('http://127.0.0.1:8000/ready', timeout=2)"]

CMD ["uvicorn", "app.main:app", "--host", "0.0.0.0", "--port", "8000", "--timeout-graceful-shutdown", "15"]
