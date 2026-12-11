#include "firevision/sensors/sensor_event_types.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>

#include "firevision/sensors/sensor_serialization.hpp"

namespace firevision::sensors {

namespace {

std::string to_lower_str(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return s;
}

std::uint64_t fnv1a_event(const std::uint8_t* data, std::size_t len) noexcept {
    constexpr std::uint64_t kOffset = 14695981039346656037ULL;
    constexpr std::uint64_t kPrime = 1099511628211ULL;
    std::uint64_t h = kOffset;
    for (std::size_t i = 0U; i < len; ++i) {
        h ^= data[i];
        h *= kPrime;
    }
    return h;
}

template <typename T>
void put_pod(std::vector<std::uint8_t>& out, const T& v) {
    const auto* p = reinterpret_cast<const std::uint8_t*>(&v);
    out.insert(out.end(), p, p + sizeof(T));
}

template <typename T>
bool get_pod(const std::vector<std::uint8_t>& in, std::size_t& off, T& v) noexcept {
    if (off + sizeof(T) > in.size()) {
        return false;
    }
    std::memcpy(&v, in.data() + off, sizeof(T));
    off += sizeof(T);
    return true;
}

void put_str(std::vector<std::uint8_t>& out, const std::string& s) {
    const std::uint32_t n = static_cast<std::uint32_t>(
        s.size() <= 512U ? s.size() : 512U);
    put_pod(out, n);
    if (n > 0U) {
        const auto* p = reinterpret_cast<const std::uint8_t*>(s.data());
        out.insert(out.end(), p, p + n);
    }
}

bool get_str(const std::vector<std::uint8_t>& in, std::size_t& off, std::string& out) {
    std::uint32_t n = 0U;
    if (!get_pod(in, off, n) || n > 512U || off + static_cast<std::size_t>(n) > in.size()) {
        return false;
    }
    out.assign(reinterpret_cast<const char*>(in.data() + off), n);
    off += static_cast<std::size_t>(n);
    return true;
}

void put_ts(std::vector<std::uint8_t>& out, const time::Timestamp& ts) {
    put_pod(out, ts.nanoseconds());
    put_pod(out, static_cast<std::uint8_t>(ts.domain()));
}

bool get_ts(const std::vector<std::uint8_t>& in, std::size_t& off, time::Timestamp& ts) noexcept {
    std::uint64_t ns = 0U;
    std::uint8_t dom = 0U;
    if (!get_pod(in, off, ns) || !get_pod(in, off, dom) || dom > 1U) {
        return false;
    }
    ts = time::Timestamp(ns, static_cast<time::ClockDomain>(dom));
    return true;
}

} // namespace

std::string make_sensor_topic(UniversalSensorType type, SensorEventKind kind) {
    const SensorCapabilities caps = default_capabilities_for(type);
    return "sensors." + to_lower_str(to_string(caps.category)) + "." +
           to_lower_str(to_string(type)) + "." + to_lower_str(to_string(kind));
}

bool match_sensor_topic(const std::string& pattern, const std::string& topic) noexcept {
    if (pattern.empty() || pattern == "*") {
        return true;
    }
    if (pattern.size() >= 2U && pattern.back() == '*' && pattern[pattern.size() - 2U] == '.') {
        const std::size_t prefix_len = pattern.size() - 1U;
        return topic.compare(0U, prefix_len, pattern, 0U, prefix_len) == 0;
    }
    return pattern == topic;
}

bool SensorEvent::operator==(const SensorEvent& other) const noexcept {
    return event_id == other.event_id && sequence == other.sequence && kind == other.kind &&
           topic == other.topic && priority == other.priority && sensor_id == other.sensor_id &&
           sensor_type == other.sensor_type && building_mapping == other.building_mapping &&
           location == other.location && sample == other.sample && health == other.health &&
           previous_health == other.previous_health && status == other.status &&
           previous_status == other.previous_status && event_time == other.event_time &&
           publish_time == other.publish_time && source_instance == other.source_instance &&
           requires_ack == other.requires_ack && retry_count == other.retry_count &&
           correlation_id == other.correlation_id && summary == other.summary;
}

bool SensorEventFilter::matches(const SensorEvent& ev) const {
    if (!match_sensor_topic(topic_pattern, ev.topic)) {
        return false;
    }
    if (static_cast<std::uint8_t>(ev.priority) < static_cast<std::uint8_t>(min_priority)) {
        return false;
    }
    if (kind.has_value() && ev.kind != *kind) {
        return false;
    }
    if (sensor_type.has_value() && ev.sensor_type != *sensor_type) {
        return false;
    }
    if (sensor_id.has_value() && ev.sensor_id != *sensor_id) {
        return false;
    }
    if (building_id.has_value() && ev.building_mapping.building_id != *building_id) {
        return false;
    }
    if (floor_id.has_value() && ev.building_mapping.floor_id != *floor_id) {
        return false;
    }
    if (zone_id.has_value() && ev.building_mapping.zone_id != *zone_id) {
        return false;
    }
    if (room_id.has_value() && ev.building_mapping.room_id != *room_id) {
        return false;
    }
    if (predicate && !predicate(ev)) {
        return false;
    }
    return true;
}

core::Status InMemorySensorIpcTransport::send_frame(const std::string& endpoint,
                                                    const std::vector<std::uint8_t>& frame_bytes) {
    if (endpoint.empty() || frame_bytes.empty()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "IPC endpoint and frame must be non-empty");
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (queue_.size() >= max_frames_) {
        return core::Status::failure(core::ErrorCode::IpcError,
                                     "InMemorySensorIpcTransport queue full");
    }
    queue_.emplace(endpoint, frame_bytes);
    return core::Status::success();
}

bool InMemorySensorIpcTransport::try_receive_frame(std::string& out_endpoint,
                                                     std::vector<std::uint8_t>& out_frame_bytes) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (queue_.empty()) {
        return false;
    }
    out_endpoint = std::move(queue_.front().first);
    out_frame_bytes = std::move(queue_.front().second);
    queue_.pop();
    return true;
}

std::size_t InMemorySensorIpcTransport::pending_frames() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size();
}

std::vector<std::uint8_t> SensorEventCodec::serialize(const SensorEvent& ev) {
    std::vector<std::uint8_t> out;
    out.reserve(256U);
    put_pod(out, kSensorEventMagic);
    put_pod(out, static_cast<std::uint16_t>(1U));
    put_pod(out, ev.event_id);
    put_pod(out, ev.sequence);
    put_pod(out, static_cast<std::uint8_t>(ev.kind));
    put_str(out, ev.topic);
    put_pod(out, static_cast<std::uint8_t>(ev.priority));
    put_pod(out, ev.sensor_id.value());
    put_pod(out, static_cast<std::uint16_t>(ev.sensor_type));

    put_pod(out, ev.building_mapping.building_id.value());
    put_pod(out, ev.building_mapping.floor_id.value());
    put_pod(out, ev.building_mapping.zone_id.value());
    put_pod(out, ev.building_mapping.room_id.value());
    put_pod(out, ev.building_mapping.attached_asset_id);
    put_str(out, ev.building_mapping.mount_surface);

    put_pod(out, ev.location.position.x);
    put_pod(out, ev.location.position.y);
    put_pod(out, ev.location.position.z);
    put_pod(out, ev.location.orientation_yaw_deg);
    put_pod(out, ev.location.orientation_pitch_deg);
    put_pod(out, ev.location.coverage_volume.min_corner.x);
    put_pod(out, ev.location.coverage_volume.min_corner.y);
    put_pod(out, ev.location.coverage_volume.min_corner.z);
    put_pod(out, ev.location.coverage_volume.max_corner.x);
    put_pod(out, ev.location.coverage_volume.max_corner.y);
    put_pod(out, ev.location.coverage_volume.max_corner.z);

    put_pod(out, static_cast<std::uint8_t>(ev.sample.has_value() ? 1U : 0U));
    if (ev.sample.has_value()) {
        const std::vector<std::uint8_t> sbytes = SensorBinaryCodec::serialize_sample(*ev.sample);
        put_pod(out, static_cast<std::uint32_t>(sbytes.size()));
        out.insert(out.end(), sbytes.begin(), sbytes.end());
    }

    put_pod(out, static_cast<std::uint8_t>(ev.health));
    put_pod(out, static_cast<std::uint8_t>(ev.previous_health));
    put_pod(out, static_cast<std::uint8_t>(ev.status));
    put_pod(out, static_cast<std::uint8_t>(ev.previous_status));
    put_ts(out, ev.event_time);
    put_ts(out, ev.publish_time);
    put_str(out, ev.source_instance);
    put_pod(out, static_cast<std::uint8_t>(ev.requires_ack ? 1U : 0U));
    put_pod(out, ev.retry_count);
    put_pod(out, ev.correlation_id);
    put_str(out, ev.summary);

    const std::uint64_t crc = fnv1a_event(out.data(), out.size());
    put_pod(out, crc);
    return out;
}

core::Result<SensorEvent> SensorEventCodec::deserialize(const std::vector<std::uint8_t>& bytes) {
    if (bytes.size() < 24U) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "SensorEvent binary frame too small");
    }
    const std::size_t payload_end = bytes.size() - sizeof(std::uint64_t);
    std::uint64_t stored_crc = 0U;
    std::memcpy(&stored_crc, bytes.data() + payload_end, sizeof(stored_crc));
    if (fnv1a_event(bytes.data(), payload_end) != stored_crc) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "SensorEvent binary frame checksum mismatch");
    }

    std::size_t off = 0U;
    std::uint32_t magic = 0U;
    std::uint16_t ver = 0U;
    if (!get_pod(bytes, off, magic) || magic != kSensorEventMagic ||
        !get_pod(bytes, off, ver) || ver != 1U) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "SensorEvent binary magic or version invalid");
    }

    SensorEvent ev;
    std::uint8_t kind_raw = 0U;
    std::uint8_t prio_raw = 0U;
    std::uint64_t sid = 0U;
    std::uint16_t stype_raw = 0U;
    if (!get_pod(bytes, off, ev.event_id) || !get_pod(bytes, off, ev.sequence) ||
        !get_pod(bytes, off, kind_raw) ||
        kind_raw > static_cast<std::uint8_t>(SensorEventKind::WatchdogExpired) ||
        !get_str(bytes, off, ev.topic) || !get_pod(bytes, off, prio_raw) ||
        prio_raw > static_cast<std::uint8_t>(events::EventPriority::Critical) ||
        !get_pod(bytes, off, sid) || !get_pod(bytes, off, stype_raw) ||
        stype_raw > static_cast<std::uint16_t>(UniversalSensorType::Ventilation)) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "SensorEvent header fields malformed");
    }
    ev.kind = static_cast<SensorEventKind>(kind_raw);
    ev.priority = static_cast<events::EventPriority>(prio_raw);
    ev.sensor_id = domain::ids::SensorId(sid);
    ev.sensor_type = static_cast<UniversalSensorType>(stype_raw);

    std::uint64_t bid = 0U;
    std::uint64_t fid = 0U;
    std::uint64_t zid = 0U;
    std::uint64_t rid = 0U;
    if (!get_pod(bytes, off, bid) || !get_pod(bytes, off, fid) || !get_pod(bytes, off, zid) ||
        !get_pod(bytes, off, rid) || !get_pod(bytes, off, ev.building_mapping.attached_asset_id) ||
        !get_str(bytes, off, ev.building_mapping.mount_surface)) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "SensorEvent mapping malformed");
    }
    ev.building_mapping.building_id = domain::ids::BuildingId(bid);
    ev.building_mapping.floor_id = domain::ids::FloorId(fid);
    ev.building_mapping.zone_id = domain::ids::ZoneId(zid);
    ev.building_mapping.room_id = domain::ids::RoomId(rid);

    if (!get_pod(bytes, off, ev.location.position.x) ||
        !get_pod(bytes, off, ev.location.position.y) ||
        !get_pod(bytes, off, ev.location.position.z) ||
        !get_pod(bytes, off, ev.location.orientation_yaw_deg) ||
        !get_pod(bytes, off, ev.location.orientation_pitch_deg) ||
        !get_pod(bytes, off, ev.location.coverage_volume.min_corner.x) ||
        !get_pod(bytes, off, ev.location.coverage_volume.min_corner.y) ||
        !get_pod(bytes, off, ev.location.coverage_volume.min_corner.z) ||
        !get_pod(bytes, off, ev.location.coverage_volume.max_corner.x) ||
        !get_pod(bytes, off, ev.location.coverage_volume.max_corner.y) ||
        !get_pod(bytes, off, ev.location.coverage_volume.max_corner.z)) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "SensorEvent location malformed");
    }

    std::uint8_t has_sample = 0U;
    if (!get_pod(bytes, off, has_sample)) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "SensorEvent sample flag missing");
    }
    if (has_sample != 0U) {
        std::uint32_t slen = 0U;
        if (!get_pod(bytes, off, slen) || slen == 0U || slen > 65536U ||
            off + static_cast<std::size_t>(slen) > payload_end) {
            return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                         "SensorEvent embedded sample length invalid");
        }
        std::vector<std::uint8_t> sbytes(
            bytes.begin() + static_cast<std::ptrdiff_t>(off),
            bytes.begin() + static_cast<std::ptrdiff_t>(off + slen));
        off += static_cast<std::size_t>(slen);
        const auto sres = SensorBinaryCodec::deserialize_sample(sbytes);
        if (!sres.ok()) {
            return sres.status();
        }
        ev.sample = sres.value();
    }

    std::uint8_t h_raw = 0U;
    std::uint8_t ph_raw = 0U;
    std::uint8_t st_raw = 0U;
    std::uint8_t pst_raw = 0U;
    std::uint8_t ack_flag = 0U;
    if (!get_pod(bytes, off, h_raw) || h_raw > static_cast<std::uint8_t>(SensorHealth::Tampered) ||
        !get_pod(bytes, off, ph_raw) ||
        ph_raw > static_cast<std::uint8_t>(SensorHealth::Tampered) ||
        !get_pod(bytes, off, st_raw) ||
        st_raw > static_cast<std::uint8_t>(SensorOperationalStatus::Decommissioned) ||
        !get_pod(bytes, off, pst_raw) ||
        pst_raw > static_cast<std::uint8_t>(SensorOperationalStatus::Decommissioned) ||
        !get_ts(bytes, off, ev.event_time) || !get_ts(bytes, off, ev.publish_time) ||
        !get_str(bytes, off, ev.source_instance) || !get_pod(bytes, off, ack_flag) ||
        !get_pod(bytes, off, ev.retry_count) || !get_pod(bytes, off, ev.correlation_id) ||
        !get_str(bytes, off, ev.summary) || off != payload_end) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "SensorEvent tail fields malformed");
    }
    ev.health = static_cast<SensorHealth>(h_raw);
    ev.previous_health = static_cast<SensorHealth>(ph_raw);
    ev.status = static_cast<SensorOperationalStatus>(st_raw);
    ev.previous_status = static_cast<SensorOperationalStatus>(pst_raw);
    ev.requires_ack = (ack_flag != 0U);
    return ev;
}

} // namespace firevision::sensors
