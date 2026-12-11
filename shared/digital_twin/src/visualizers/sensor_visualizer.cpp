#include "firevision/digital_twin/visualizers/sensor_visualizer.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <utility>

#include "firevision/digital_twin/rendering/mesh_builder.hpp"

namespace firevision::digital_twin {

namespace {

template <typename T>
void copy_vec(std::vector<T>& dst, const std::vector<T>& src) {
    dst.clear();
    dst.reserve(src.size());
    for (const auto& x : src) {
        dst.push_back(x);
    }
}

EpistemicVisualStatus map_epistemic(sensors::SensorHealth h,
                                    sensors::SensorDataQuality q,
                                    bool offline,
                                    bool simulated) noexcept {
    if (simulated) {
        return EpistemicVisualStatus::Simulated;
    }
    if (offline || h == sensors::SensorHealth::Offline || q == sensors::SensorDataQuality::Stale) {
        return EpistemicVisualStatus::Stale;
    }
    if (h == sensors::SensorHealth::Faulted || h == sensors::SensorHealth::Tampered ||
        q == sensors::SensorDataQuality::OutOfRange ||
        q == sensors::SensorDataQuality::CalibrationExpired) {
        return EpistemicVisualStatus::Invalid;
    }
    if (h == sensors::SensorHealth::Unknown || q == sensors::SensorDataQuality::Unknown) {
        return EpistemicVisualStatus::Unknown;
    }
    return EpistemicVisualStatus::Known;
}

std::string format_readout(sensors::UniversalSensorType type,
                           double val,
                           bool bin,
                           const std::string& unit,
                           bool offline,
                           bool alarm) {
    std::ostringstream os;
    os << sensors::to_string(type) << ": ";
    if (offline) {
        os << "OFFLINE";
        return os.str();
    }
    switch (type) {
        case sensors::UniversalSensorType::Door:
        case sensors::UniversalSensorType::Window:
        case sensors::UniversalSensorType::Sprinkler:
        case sensors::UniversalSensorType::FireAlarm:
        case sensors::UniversalSensorType::ManualSwitch:
        case sensors::UniversalSensorType::Motion:
        case sensors::UniversalSensorType::Flame:
            os << (bin ? "ACTIVE" : "CLEAR");
            break;
        default:
            os << (std::round(val * 10.0) / 10.0);
            if (!unit.empty()) {
                os << " " << unit;
            }
            break;
    }
    if (alarm) {
        os << " [ALARM]";
    }
    return os.str();
}

} // namespace

bool SensorVisualState::operator==(const SensorVisualState& other) const noexcept {
    return sensor_id == other.sensor_id && type == other.type &&
           glyph_shape == other.glyph_shape && building_id == other.building_id &&
           floor_id == other.floor_id && zone_id == other.zone_id && room_id == other.room_id &&
           position == other.position && operational_status == other.operational_status &&
           health == other.health && quality == other.quality &&
           std::fabs(battery_percent - other.battery_percent) <= 1e-6 &&
           std::fabs(confidence - other.confidence) <= 1e-6 &&
           std::fabs(signal_quality - other.signal_quality) <= 1e-6 &&
           comms_status == other.comms_status && alarm_active == other.alarm_active &&
           offline == other.offline && simulated == other.simulated &&
           epistemic == other.epistemic && formatted_readout == other.formatted_readout;
}

SensorVisualizationFrame::SensorVisualizationFrame(const SensorVisualizationFrame& other)
    : generated_at(other.generated_at),
      active_floor_filter(other.active_floor_filter),
      blink_phase(other.blink_phase),
      total_sensors(other.total_sensors),
      alarm_count(other.alarm_count),
      offline_count(other.offline_count) {
    copy_vec(sensors, other.sensors);
    copy_vec(glyph_meshes, other.glyph_meshes);
    copy_vec(labels, other.labels);
}

SensorVisualizationFrame& SensorVisualizationFrame::operator=(
    const SensorVisualizationFrame& other) {
    if (this == &other) {
        return *this;
    }
    generated_at = other.generated_at;
    active_floor_filter = other.active_floor_filter;
    blink_phase = other.blink_phase;
    total_sensors = other.total_sensors;
    alarm_count = other.alarm_count;
    offline_count = other.offline_count;
    copy_vec(sensors, other.sensors);
    copy_vec(glyph_meshes, other.glyph_meshes);
    copy_vec(labels, other.labels);
    return *this;
}

SensorVisualizer::SensorVisualizer(std::string visualizer_id)
    : id_(visualizer_id.empty() ? "dt-sensor-visualizer" : std::move(visualizer_id)) {}

SensorGlyphShape SensorVisualizer::shape_for(sensors::UniversalSensorType type) noexcept {
    using T = sensors::UniversalSensorType;
    switch (type) {
        case T::ThermalCamera:
        case T::RgbCamera: return SensorGlyphShape::CameraCone;
        case T::Radar: return SensorGlyphShape::RadarArc;
        case T::Door:
        case T::Window:
        case T::Elevator: return SensorGlyphShape::PortalBadge;
        case T::FireAlarm:
        case T::ManualSwitch:
        case T::Flame: return SensorGlyphShape::Triangle;
        case T::Smoke:
        case T::Heat:
        case T::CO:
        case T::CO2:
        case T::Gas: return SensorGlyphShape::Diamond;
        case T::Power:
        case T::UPS:
        case T::HVAC:
        case T::Ventilation: return SensorGlyphShape::Hexagon;
        default: return SensorGlyphShape::Circle;
    }
}

void SensorVisualizer::upsert_descriptor(const sensors::UniversalSensorDescriptor& desc) {
    if (!desc.id.is_valid()) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    auto& s = sensors_[desc.id.value()];
    s.sensor_id = desc.id.value();
    s.type = desc.type;
    s.glyph_shape = shape_for(desc.type);
    s.building_id = desc.building_mapping.building_id.value();
    s.floor_id = desc.building_mapping.floor_id.value();
    s.zone_id = desc.building_mapping.zone_id.value();
    s.room_id = desc.building_mapping.room_id.value();
    s.position = desc.location.position;
    s.operational_status = desc.status;
    s.health = desc.health;
    s.quality = desc.quality;
    s.confidence = desc.confidence;
    s.unit_symbol = desc.capabilities.unit_symbol;
    s.offline = (desc.health == sensors::SensorHealth::Offline);
    s.comms_status = s.offline ? SensorCommsLinkStatus::Offline
                               : (s.signal_quality < 0.4 ? SensorCommsLinkStatus::WeakSignal
                                                         : SensorCommsLinkStatus::Connected);
    s.epistemic = map_epistemic(s.health, s.quality, s.offline, s.simulated);
    s.formatted_readout =
        format_readout(s.type, s.calibrated_value, s.binary_state, s.unit_symbol, s.offline,
                       s.alarm_active);
}

sensors::DeliveryAck SensorVisualizer::on_sensor_event(const sensors::SensorEvent& event) {
    sensors::DeliveryAck ack;
    ack.event_id = event.event_id;
    ack.subscriber_name = id_;

    if (!event.sensor_id.is_valid()) {
        ack.accepted = false;
        ack.reason = "Invalid sensor_id";
        return ack;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (event.kind == sensors::SensorEventKind::SensorRemoved) {
        sensors_.erase(event.sensor_id.value());
        ack.accepted = true;
        return ack;
    }

    auto& s = sensors_[event.sensor_id.value()];
    s.sensor_id = event.sensor_id.value();
    s.type = event.sensor_type;
    s.glyph_shape = shape_for(event.sensor_type);
    s.building_id = event.building_mapping.building_id.value();
    s.floor_id = event.building_mapping.floor_id.value();
    s.zone_id = event.building_mapping.zone_id.value();
    s.room_id = event.building_mapping.room_id.value();
    s.position = event.location.position;
    s.operational_status = event.status;
    s.health = event.health;
    s.sequence = event.sequence;

    if (event.kind == sensors::SensorEventKind::WatchdogExpired) {
        s.offline = true;
        s.comms_status = SensorCommsLinkStatus::WatchdogExpired;
    } else if (event.health == sensors::SensorHealth::Offline) {
        s.offline = true;
        s.comms_status = SensorCommsLinkStatus::Offline;
    } else {
        s.offline = false;
        s.comms_status = (s.signal_quality < 0.4) ? SensorCommsLinkStatus::WeakSignal
                                                  : SensorCommsLinkStatus::Connected;
    }

    if (event.kind == sensors::SensorEventKind::ThresholdAlert) {
        s.alarm_active = true;
    }

    if (event.sample.has_value()) {
        const auto& smp = *event.sample;
        s.calibrated_value = smp.calibrated_value;
        s.binary_state = smp.binary_state;
        s.confidence = smp.confidence;
        s.quality = smp.quality;
        s.unit_symbol = smp.unit_symbol;
        s.last_sample_at = smp.event_time;
        s.simulated = smp.simulated;
        if (smp.binary_state &&
            (s.type == sensors::UniversalSensorType::Flame ||
             s.type == sensors::UniversalSensorType::FireAlarm ||
             s.type == sensors::UniversalSensorType::ManualSwitch)) {
            s.alarm_active = true;
        }
    } else {
        s.last_sample_at = event.event_time;
    }

    s.epistemic = map_epistemic(s.health, s.quality, s.offline, s.simulated);
    s.formatted_readout =
        format_readout(s.type, s.calibrated_value, s.binary_state, s.unit_symbol, s.offline,
                       s.alarm_active);
    ack.accepted = true;
    return ack;
}

void SensorVisualizer::update_telemetry_link(std::uint64_t sensor_id,
                                             double battery_percent,
                                             double signal_quality,
                                             double rssi_dbm) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = sensors_.find(sensor_id);
    if (it == sensors_.end()) {
        return;
    }
    it->second.battery_percent = std::clamp(battery_percent, 0.0, 100.0);
    it->second.signal_quality = std::clamp(signal_quality, 0.0, 1.0);
    it->second.rssi_dbm = rssi_dbm;
    if (!it->second.offline) {
        it->second.comms_status = (it->second.signal_quality < 0.4)
                                      ? SensorCommsLinkStatus::WeakSignal
                                      : SensorCommsLinkStatus::Connected;
    }
}

std::size_t SensorVisualizer::evaluate_offline_timeouts(const time::Timestamp& now,
                                                        std::uint64_t timeout_ns) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::size_t timed_out = 0U;
    for (auto& [sid, s] : sensors_) {
        (void)sid;
        if (s.last_sample_at.nanoseconds() > 0U &&
            now.nanoseconds() > s.last_sample_at.nanoseconds() &&
            (now.nanoseconds() - s.last_sample_at.nanoseconds()) >= timeout_ns) {
            s.offline = true;
            s.comms_status = SensorCommsLinkStatus::WatchdogExpired;
            s.epistemic = EpistemicVisualStatus::Stale;
            s.formatted_readout =
                format_readout(s.type, s.calibrated_value, s.binary_state, s.unit_symbol, true,
                               s.alarm_active);
            ++timed_out;
        }
    }
    return timed_out;
}

bool SensorVisualizer::remove_sensor(std::uint64_t sensor_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    return sensors_.erase(sensor_id) > 0U;
}

void SensorVisualizer::set_floor_filter(std::optional<std::uint64_t> floor_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    floor_filter_ = floor_id;
}

void SensorVisualizer::set_type_filter(std::optional<sensors::UniversalSensorType> type) {
    std::lock_guard<std::mutex> lock(mutex_);
    type_filter_ = type;
}

SensorVisualizationFrame SensorVisualizer::build_frame(const time::Timestamp& now,
                                                       double blink_phase) const {
    std::lock_guard<std::mutex> lock(mutex_);
    SensorVisualizationFrame out;
    out.generated_at = now;
    out.active_floor_filter = floor_filter_;
    out.blink_phase = std::clamp(blink_phase, 0.0, 1.0);
    out.sensors.reserve(sensors_.size());
    out.glyph_meshes.reserve(sensors_.size());
    out.labels.reserve(sensors_.size());

    const float pulse = 0.5f + 0.5f * static_cast<float>(std::sin(out.blink_phase * 6.2831853));

    for (const auto& [sid, src] : sensors_) {
        (void)sid;
        if (floor_filter_.has_value() && src.floor_id != *floor_filter_) {
            continue;
        }
        if (type_filter_.has_value() && src.type != *type_filter_) {
            continue;
        }

        SensorVisualState s = src;
        ColorRgba base = palette::kPrimary;
        if (s.alarm_active) {
            base = ColorRgba{palette::kDanger.r, palette::kDanger.g * (0.4f + 0.6f * pulse),
                             palette::kDanger.b * (0.4f + 0.6f * pulse), 0.70f + 0.30f * pulse};
            ++out.alarm_count;
        } else if (s.health == sensors::SensorHealth::Degraded || s.battery_percent < 20.0 ||
                   s.comms_status == SensorCommsLinkStatus::WeakSignal) {
            base = palette::kWarning;
        } else if (s.health == sensors::SensorHealth::Healthy) {
            base = palette::kSuccess;
        }

        if (s.offline) {
            ++out.offline_count;
        }

        s.glyph_color = LayerManager::apply_epistemic_override(base, s.epistemic);
        const double radius = s.alarm_active ? 0.34 : 0.24;
        out.glyph_meshes.push_back(MeshBuilder::build_box(
            {s.position.x - radius, s.position.y - radius, s.position.z - radius},
            {s.position.x + radius, s.position.y + radius, s.position.z + radius},
            s.glyph_color, s.sensor_id));

        TwinLabelItem lbl;
        lbl.node_id = s.sensor_id;
        lbl.floor_id = s.floor_id;
        lbl.world_position = {s.position.x, s.position.y, s.position.z + 0.45};
        lbl.text = s.formatted_readout;
        lbl.epistemic = s.epistemic;
        lbl.color = LayerManager::apply_epistemic_override(palette::kText, s.epistemic);
        out.labels.push_back(std::move(lbl));
        out.sensors.push_back(std::move(s));
    }

    out.total_sensors = out.sensors.size();
    return out;
}

std::optional<SensorVisualState> SensorVisualizer::find_sensor(std::uint64_t sensor_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = sensors_.find(sensor_id);
    if (it == sensors_.end()) {
        return std::nullopt;
    }
    return it->second;
}

std::size_t SensorVisualizer::sensor_count() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return sensors_.size();
}

} // namespace firevision::digital_twin
