"""Event translation & engineering-unit normalization from raw QNX IPC packets."""

from __future__ import annotations

from typing import Literal

from app.core.errors import BadRequestGatewayError
from app.qnx.protocol import NormalizedTwinEvent, QnxIpcMessage, QnxMessageType

_MSG_TOPIC_MAP: dict[
    QnxMessageType,
    Literal["sensor", "fire", "firefighter", "robot", "timeline", "telemetry"],
] = {
    "QNX_EVT_SENSOR_READ": "sensor",
    "QNX_EVT_FIRE_CELL": "fire",
    "QNX_EVT_RESPONDER_SCBA": "firefighter",
    "QNX_EVT_ROBOT_STATUS": "robot",
    "QNX_EVT_TIMELINE_LOG": "timeline",
    "QNX_EVT_HEARTBEAT": "telemetry",
}


class QnxEventTranslator:
    """Translates raw QNX Neutrino packets into canonical FireVision Twin events."""

    def translate(self, msg: QnxIpcMessage, *, current_tick: int) -> NormalizedTwinEvent:
        topic = _MSG_TOPIC_MAP.get(msg.msgType)
        if topic is None:
            raise BadRequestGatewayError(
                f"Inbound QNX message type '{msg.msgType}' is not a telemetry event"
            )

        timestamp_ms = max(0, msg.timestampNs // 1_000_000)
        normalized = self._normalize_payload(msg.msgType, msg.payload)
        tick = current_tick
        raw_tick = normalized.get("tick")
        if isinstance(raw_tick, int) and not isinstance(raw_tick, bool) and raw_tick >= 0:
            tick = raw_tick

        return NormalizedTwinEvent(
            eventId=f"qnx-{msg.senderService}-{msg.sequence}",
            rawMsgType=msg.msgType,
            targetTopic=topic,
            tick=tick,
            timestampMs=timestamp_ms,
            sourceService=msg.senderService,
            bsmVersion=msg.bsmVersion,
            normalizedPayload=normalized,
        )

    def _normalize_payload(
        self, msg_type: QnxMessageType, payload: dict[str, object]
    ) -> dict[str, object]:
        out: dict[str, object] = dict(payload)

        if msg_type == "QNX_EVT_SENSOR_READ":
            if "sensor_id" not in out and "id" not in out:
                raise BadRequestGatewayError("QNX_EVT_SENSOR_READ missing sensor_id/id")
            sensor_id = out.pop("sensor_id", out.get("id"))
            out["id"] = int(str(sensor_id))
            unit = str(out.get("unit", "C"))
            val = float(str(out.get("value", 0.0)))
            if unit == "K":
                val = round(val - 273.15, 2)
                unit = "C"
            out["value"] = round(val, 2)
            out["unit"] = unit

        elif msg_type == "QNX_EVT_RESPONDER_SCBA":
            if "firefighter_id" not in out and "id" not in out:
                raise BadRequestGatewayError("QNX_EVT_RESPONDER_SCBA missing firefighter_id/id")
            ff_id = out.pop("firefighter_id", out.get("id"))
            out["id"] = int(str(ff_id))
            if "scba_mbar" in out:
                mbar = float(str(out.pop("scba_mbar")))
                out["scbaPressureBar"] = round(mbar / 1000.0, 2)

        elif msg_type == "QNX_EVT_ROBOT_STATUS":
            if "robot_id" not in out and "id" not in out:
                raise BadRequestGatewayError("QNX_EVT_ROBOT_STATUS missing robot_id/id")
            r_id = out.pop("robot_id", out.get("id"))
            out["id"] = int(str(r_id))
            if "estop" in out:
                out["estopEngaged"] = bool(out.pop("estop"))
            if "temp_k" in out:
                out["temperatureC"] = round(float(str(out.pop("temp_k"))) - 273.15, 2)

        elif msg_type == "QNX_EVT_FIRE_CELL":
            if "fire_id" not in out and "id" not in out:
                raise BadRequestGatewayError("QNX_EVT_FIRE_CELL missing fire_id/id")
            f_id = out.pop("fire_id", out.get("id"))
            out["id"] = int(str(f_id))

        elif msg_type == "QNX_EVT_TIMELINE_LOG":
            out.setdefault("severity", "Info")
            out.setdefault("summary", "QNX telemetry event")

        return out
