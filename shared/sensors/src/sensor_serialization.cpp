#include "firevision/sensors/sensor_serialization.hpp"

#include <cstring>
#include <sstream>

namespace firevision::sensors {

namespace {

std::uint64_t fnv1a_bytes(const std::uint8_t* data, std::size_t len) noexcept {
    constexpr std::uint64_t kOffset = 14695981039346656037ULL;
    constexpr std::uint64_t kPrime = 1099511628211ULL;
    std::uint64_t hash = kOffset;
    for (std::size_t i = 0U; i < len; ++i) {
        hash ^= data[i];
        hash *= kPrime;
    }
    return hash;
}

template <typename T>
void append_pod(std::vector<std::uint8_t>& out, const T& val) {
    const auto* raw = reinterpret_cast<const std::uint8_t*>(&val);
    out.insert(out.end(), raw, raw + sizeof(T));
}

template <typename T>
bool read_pod(const std::vector<std::uint8_t>& data, std::size_t& offset, T& out) noexcept {
    if (offset + sizeof(T) > data.size()) {
        return false;
    }
    std::memcpy(&out, data.data() + offset, sizeof(T));
    offset += sizeof(T);
    return true;
}

void append_string(std::vector<std::uint8_t>& out, const std::string& s) {
    const std::uint32_t len = static_cast<std::uint32_t>(
        s.size() <= kMaxCodecStringBytes ? s.size() : kMaxCodecStringBytes);
    append_pod(out, len);
    if (len > 0U) {
        const auto* raw = reinterpret_cast<const std::uint8_t*>(s.data());
        out.insert(out.end(), raw, raw + len);
    }
}

bool read_string(const std::vector<std::uint8_t>& data, std::size_t& offset, std::string& out) {
    std::uint32_t len = 0U;
    if (!read_pod(data, offset, len) || len > kMaxCodecStringBytes ||
        offset + static_cast<std::size_t>(len) > data.size()) {
        return false;
    }
    out.assign(reinterpret_cast<const char*>(data.data() + offset), len);
    offset += static_cast<std::size_t>(len);
    return true;
}

void append_timestamp(std::vector<std::uint8_t>& out, const time::Timestamp& ts) {
    append_pod(out, ts.nanoseconds());
    const auto dom = static_cast<std::uint8_t>(ts.domain());
    append_pod(out, dom);
}

bool read_timestamp(const std::vector<std::uint8_t>& data,
                    std::size_t& offset,
                    time::Timestamp& out) noexcept {
    std::uint64_t ns = 0U;
    std::uint8_t dom_raw = 0U;
    if (!read_pod(data, offset, ns) || !read_pod(data, offset, dom_raw) || dom_raw > 1U) {
        return false;
    }
    out = time::Timestamp(ns, static_cast<time::ClockDomain>(dom_raw));
    return true;
}

void write_descriptor_body(std::vector<std::uint8_t>& out, const UniversalSensorDescriptor& d) {
    append_pod(out, d.id.value());
    append_pod(out, static_cast<std::uint16_t>(d.type));

    append_string(out, d.metadata.name);
    append_string(out, d.metadata.model);
    append_string(out, d.metadata.manufacturer);
    append_string(out, d.metadata.serial_number);
    append_string(out, d.metadata.firmware_version);
    append_string(out, d.metadata.hardware_revision);
    append_pod(out, d.metadata.sampling_period_ms);
    const auto tag_count = static_cast<std::uint32_t>(
        d.metadata.tags.size() <= kMaxCodecTagCount ? d.metadata.tags.size() : kMaxCodecTagCount);
    append_pod(out, tag_count);
    for (std::uint32_t i = 0U; i < tag_count; ++i) {
        append_string(out, d.metadata.tags[i]);
    }

    append_pod(out, d.location.position.x);
    append_pod(out, d.location.position.y);
    append_pod(out, d.location.position.z);
    append_pod(out, d.location.orientation_yaw_deg);
    append_pod(out, d.location.orientation_pitch_deg);
    append_pod(out, d.location.coverage_volume.min_corner.x);
    append_pod(out, d.location.coverage_volume.min_corner.y);
    append_pod(out, d.location.coverage_volume.min_corner.z);
    append_pod(out, d.location.coverage_volume.max_corner.x);
    append_pod(out, d.location.coverage_volume.max_corner.y);
    append_pod(out, d.location.coverage_volume.max_corner.z);

    append_pod(out, d.building_mapping.building_id.value());
    append_pod(out, d.building_mapping.floor_id.value());
    append_pod(out, d.building_mapping.zone_id.value());
    append_pod(out, d.building_mapping.room_id.value());
    append_pod(out, d.building_mapping.attached_asset_id);
    append_string(out, d.building_mapping.mount_surface);

    append_string(out, d.calibration.calibration_id);
    append_pod(out, d.calibration.gain);
    append_pod(out, d.calibration.offset);
    append_pod(out, d.calibration.min_valid_value);
    append_pod(out, d.calibration.max_valid_value);
    append_timestamp(out, d.calibration.calibrated_at);
    append_timestamp(out, d.calibration.expires_at);
    append_pod(out, static_cast<std::int64_t>(d.calibration.calibration_ttl.count()));
    append_pod(out, static_cast<std::uint8_t>(d.calibration.calibrated ? 1U : 0U));

    append_pod(out, static_cast<std::uint8_t>(d.status));
    append_pod(out, static_cast<std::uint8_t>(d.health));
    append_pod(out, d.confidence);
    append_pod(out, static_cast<std::uint8_t>(d.quality));
    append_timestamp(out, d.created_at);
    append_timestamp(out, d.updated_at);
    append_timestamp(out, d.last_sample_at);
    append_pod(out, static_cast<std::int64_t>(d.max_reading_age.count()));

    append_string(out, d.owner.component);
    append_string(out, d.owner.service_instance);
    append_string(out, d.owner.operator_group);
    append_pod(out, d.owner.owner_thread_token);

    append_pod(out, d.statistics.samples_accepted);
    append_pod(out, d.statistics.samples_rejected);
    append_pod(out, d.statistics.out_of_range_count);
    append_pod(out, d.statistics.duplicate_sequence_count);
    append_pod(out, d.statistics.stale_count);
    append_pod(out, d.statistics.fault_count);
    append_pod(out, d.statistics.events_published);
    append_pod(out, d.statistics.last_sequence);
    append_pod(out, d.statistics.min_latency_ns);
    append_pod(out, d.statistics.max_latency_ns);
    append_pod(out, d.statistics.total_latency_ns);

    append_pod(out, static_cast<std::uint8_t>(d.capabilities.category));
    append_pod(out, static_cast<std::uint8_t>(d.capabilities.payload_kind));
    append_pod(out, static_cast<std::uint8_t>(d.capabilities.safety_critical ? 1U : 0U));
    append_pod(out, static_cast<std::uint8_t>(d.capabilities.supports_actuation_feedback ? 1U : 0U));
    append_pod(out, d.capabilities.default_min_value);
    append_pod(out, d.capabilities.default_max_value);
    append_pod(out, static_cast<std::int64_t>(d.capabilities.default_max_age.count()));
    append_string(out, d.capabilities.unit_symbol);
}

bool read_descriptor_body(const std::vector<std::uint8_t>& data,
                          std::size_t& offset,
                          UniversalSensorDescriptor& d) {
    std::uint64_t sid = 0U;
    std::uint16_t raw_type = 0U;
    if (!read_pod(data, offset, sid) || !read_pod(data, offset, raw_type) ||
        raw_type > static_cast<std::uint16_t>(UniversalSensorType::Ventilation)) {
        return false;
    }
    d.id = domain::ids::SensorId(sid);
    d.type = static_cast<UniversalSensorType>(raw_type);

    std::uint32_t tag_count = 0U;
    if (!read_string(data, offset, d.metadata.name) ||
        !read_string(data, offset, d.metadata.model) ||
        !read_string(data, offset, d.metadata.manufacturer) ||
        !read_string(data, offset, d.metadata.serial_number) ||
        !read_string(data, offset, d.metadata.firmware_version) ||
        !read_string(data, offset, d.metadata.hardware_revision) ||
        !read_pod(data, offset, d.metadata.sampling_period_ms) ||
        !read_pod(data, offset, tag_count) || tag_count > kMaxCodecTagCount) {
        return false;
    }
    d.metadata.tags.clear();
    d.metadata.tags.reserve(tag_count);
    for (std::uint32_t i = 0U; i < tag_count; ++i) {
        std::string tag;
        if (!read_string(data, offset, tag)) {
            return false;
        }
        d.metadata.tags.push_back(std::move(tag));
    }

    if (!read_pod(data, offset, d.location.position.x) ||
        !read_pod(data, offset, d.location.position.y) ||
        !read_pod(data, offset, d.location.position.z) ||
        !read_pod(data, offset, d.location.orientation_yaw_deg) ||
        !read_pod(data, offset, d.location.orientation_pitch_deg) ||
        !read_pod(data, offset, d.location.coverage_volume.min_corner.x) ||
        !read_pod(data, offset, d.location.coverage_volume.min_corner.y) ||
        !read_pod(data, offset, d.location.coverage_volume.min_corner.z) ||
        !read_pod(data, offset, d.location.coverage_volume.max_corner.x) ||
        !read_pod(data, offset, d.location.coverage_volume.max_corner.y) ||
        !read_pod(data, offset, d.location.coverage_volume.max_corner.z)) {
        return false;
    }

    std::uint64_t bid = 0U;
    std::uint64_t fid = 0U;
    std::uint64_t zid = 0U;
    std::uint64_t rid = 0U;
    if (!read_pod(data, offset, bid) || !read_pod(data, offset, fid) ||
        !read_pod(data, offset, zid) || !read_pod(data, offset, rid) ||
        !read_pod(data, offset, d.building_mapping.attached_asset_id) ||
        !read_string(data, offset, d.building_mapping.mount_surface)) {
        return false;
    }
    d.building_mapping.building_id = domain::ids::BuildingId(bid);
    d.building_mapping.floor_id = domain::ids::FloorId(fid);
    d.building_mapping.zone_id = domain::ids::ZoneId(zid);
    d.building_mapping.room_id = domain::ids::RoomId(rid);

    std::int64_t cal_ttl_ms = 0;
    std::uint8_t cal_flag = 0U;
    if (!read_string(data, offset, d.calibration.calibration_id) ||
        !read_pod(data, offset, d.calibration.gain) ||
        !read_pod(data, offset, d.calibration.offset) ||
        !read_pod(data, offset, d.calibration.min_valid_value) ||
        !read_pod(data, offset, d.calibration.max_valid_value) ||
        !read_timestamp(data, offset, d.calibration.calibrated_at) ||
        !read_timestamp(data, offset, d.calibration.expires_at) ||
        !read_pod(data, offset, cal_ttl_ms) || !read_pod(data, offset, cal_flag)) {
        return false;
    }
    d.calibration.calibration_ttl = std::chrono::milliseconds(cal_ttl_ms);
    d.calibration.calibrated = (cal_flag != 0U);

    std::uint8_t raw_status = 0U;
    std::uint8_t raw_health = 0U;
    std::uint8_t raw_quality = 0U;
    std::int64_t max_age_ms = 0;
    if (!read_pod(data, offset, raw_status) ||
        raw_status > static_cast<std::uint8_t>(SensorOperationalStatus::Decommissioned) ||
        !read_pod(data, offset, raw_health) ||
        raw_health > static_cast<std::uint8_t>(SensorHealth::Tampered) ||
        !read_pod(data, offset, d.confidence) || !read_pod(data, offset, raw_quality) ||
        raw_quality > static_cast<std::uint8_t>(SensorDataQuality::Simulated) ||
        !read_timestamp(data, offset, d.created_at) ||
        !read_timestamp(data, offset, d.updated_at) ||
        !read_timestamp(data, offset, d.last_sample_at) || !read_pod(data, offset, max_age_ms)) {
        return false;
    }
    d.status = static_cast<SensorOperationalStatus>(raw_status);
    d.health = static_cast<SensorHealth>(raw_health);
    d.quality = static_cast<SensorDataQuality>(raw_quality);
    d.max_reading_age = std::chrono::milliseconds(max_age_ms);

    if (!read_string(data, offset, d.owner.component) ||
        !read_string(data, offset, d.owner.service_instance) ||
        !read_string(data, offset, d.owner.operator_group) ||
        !read_pod(data, offset, d.owner.owner_thread_token)) {
        return false;
    }

    if (!read_pod(data, offset, d.statistics.samples_accepted) ||
        !read_pod(data, offset, d.statistics.samples_rejected) ||
        !read_pod(data, offset, d.statistics.out_of_range_count) ||
        !read_pod(data, offset, d.statistics.duplicate_sequence_count) ||
        !read_pod(data, offset, d.statistics.stale_count) ||
        !read_pod(data, offset, d.statistics.fault_count) ||
        !read_pod(data, offset, d.statistics.events_published) ||
        !read_pod(data, offset, d.statistics.last_sequence) ||
        !read_pod(data, offset, d.statistics.min_latency_ns) ||
        !read_pod(data, offset, d.statistics.max_latency_ns) ||
        !read_pod(data, offset, d.statistics.total_latency_ns)) {
        return false;
    }

    std::uint8_t raw_cat = 0U;
    std::uint8_t raw_pk = 0U;
    std::uint8_t raw_sc = 0U;
    std::uint8_t raw_af = 0U;
    std::int64_t def_age = 0;
    if (!read_pod(data, offset, raw_cat) ||
        raw_cat > static_cast<std::uint8_t>(SensorCategory::BuildingInfrastructure) ||
        !read_pod(data, offset, raw_pk) ||
        raw_pk > static_cast<std::uint8_t>(SensorPayloadKind::RadarTargets) ||
        !read_pod(data, offset, raw_sc) || !read_pod(data, offset, raw_af) ||
        !read_pod(data, offset, d.capabilities.default_min_value) ||
        !read_pod(data, offset, d.capabilities.default_max_value) ||
        !read_pod(data, offset, def_age) ||
        !read_string(data, offset, d.capabilities.unit_symbol)) {
        return false;
    }
    d.capabilities.category = static_cast<SensorCategory>(raw_cat);
    d.capabilities.payload_kind = static_cast<SensorPayloadKind>(raw_pk);
    d.capabilities.safety_critical = (raw_sc != 0U);
    d.capabilities.supports_actuation_feedback = (raw_af != 0U);
    d.capabilities.default_max_age = std::chrono::milliseconds(def_age);

    return true;
}

std::vector<std::uint8_t> wrap_packet(std::uint8_t kind, const std::vector<std::uint8_t>& body) {
    std::vector<std::uint8_t> out;
    out.reserve(body.size() + 24U);
    append_pod(out, kUniversalSensorMagic);
    append_pod(out, kUniversalSensorContractVersion.major);
    append_pod(out, kUniversalSensorContractVersion.minor);
    append_pod(out, kUniversalSensorContractVersion.patch);
    append_pod(out, kind);
    out.insert(out.end(), body.begin(), body.end());
    const std::uint64_t checksum = fnv1a_bytes(out.data(), out.size());
    append_pod(out, checksum);
    return out;
}

bool unwrap_packet(const std::vector<std::uint8_t>& bytes,
                   std::uint8_t expected_kind,
                   std::size_t& out_body_offset,
                   std::size_t& out_body_end) noexcept {
    if (bytes.size() < 20U) {
        return false;
    }
    const std::size_t payload_end = bytes.size() - sizeof(std::uint64_t);
    std::uint64_t stored_crc = 0U;
    std::memcpy(&stored_crc, bytes.data() + payload_end, sizeof(stored_crc));
    if (fnv1a_bytes(bytes.data(), payload_end) != stored_crc) {
        return false;
    }
    std::size_t offset = 0U;
    std::uint32_t magic = 0U;
    std::uint16_t maj = 0U;
    std::uint16_t min_v = 0U;
    std::uint16_t patch_v = 0U;
    std::uint8_t kind = 0U;
    if (!read_pod(bytes, offset, magic) || magic != kUniversalSensorMagic ||
        !read_pod(bytes, offset, maj) || !read_pod(bytes, offset, min_v) ||
        !read_pod(bytes, offset, patch_v) || maj != kUniversalSensorContractVersion.major ||
        !read_pod(bytes, offset, kind) || kind != expected_kind) {
        return false;
    }
    (void)min_v;
    (void)patch_v;
    out_body_offset = offset;
    out_body_end = payload_end;
    return true;
}

std::string json_escape(const std::string& in) {
    std::string out;
    out.reserve(in.size() + 4U);
    for (char ch : in) {
        switch (ch) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out.push_back(ch); break;
        }
    }
    return out;
}

} // namespace

std::vector<std::uint8_t> SensorBinaryCodec::serialize_descriptor(
    const UniversalSensorDescriptor& d) {
    std::vector<std::uint8_t> body;
    write_descriptor_body(body, d);
    return wrap_packet(1U, body);
}

core::Result<UniversalSensorDescriptor> SensorBinaryCodec::deserialize_descriptor(
    const std::vector<std::uint8_t>& bytes) {
    std::size_t offset = 0U;
    std::size_t body_end = 0U;
    if (!unwrap_packet(bytes, 1U, offset, body_end)) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "Sensor descriptor binary header/checksum invalid");
    }
    UniversalSensorDescriptor out;
    if (!read_descriptor_body(bytes, offset, out) || offset != body_end) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "Sensor descriptor binary payload truncated or malformed");
    }
    return out;
}

std::vector<std::uint8_t> SensorBinaryCodec::serialize_sample(const SensorSample& s) {
    std::vector<std::uint8_t> body;
    append_pod(body, s.sensor_id.value());
    append_pod(body, static_cast<std::uint16_t>(s.type));
    append_pod(body, s.sequence);
    append_pod(body, static_cast<std::uint8_t>(s.payload_kind));
    append_pod(body, s.raw_value);
    append_pod(body, s.calibrated_value);
    append_pod(body, static_cast<std::uint8_t>(s.binary_state ? 1U : 0U));
    append_pod(body, s.integer_count);
    append_pod(body, s.frame_width);
    append_pod(body, s.frame_height);
    append_pod(body, s.frame_payload_bytes);
    append_pod(body, s.target_count);
    append_pod(body, s.confidence);
    append_pod(body, static_cast<std::uint8_t>(s.quality));
    append_timestamp(body, s.event_time);
    append_timestamp(body, s.receive_time);
    append_string(body, s.unit_symbol);
    append_string(body, s.calibration_id);
    append_pod(body, static_cast<std::uint8_t>(s.simulated ? 1U : 0U));
    return wrap_packet(2U, body);
}

core::Result<SensorSample> SensorBinaryCodec::deserialize_sample(
    const std::vector<std::uint8_t>& bytes) {
    std::size_t offset = 0U;
    std::size_t body_end = 0U;
    if (!unwrap_packet(bytes, 2U, offset, body_end)) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "Sensor sample binary header/checksum invalid");
    }
    SensorSample s;
    std::uint64_t sid = 0U;
    std::uint16_t raw_type = 0U;
    std::uint8_t raw_pk = 0U;
    std::uint8_t bin_flag = 0U;
    std::uint8_t raw_q = 0U;
    std::uint8_t sim_flag = 0U;
    if (!read_pod(bytes, offset, sid) || !read_pod(bytes, offset, raw_type) ||
        raw_type > static_cast<std::uint16_t>(UniversalSensorType::Ventilation) ||
        !read_pod(bytes, offset, s.sequence) || !read_pod(bytes, offset, raw_pk) ||
        raw_pk > static_cast<std::uint8_t>(SensorPayloadKind::RadarTargets) ||
        !read_pod(bytes, offset, s.raw_value) || !read_pod(bytes, offset, s.calibrated_value) ||
        !read_pod(bytes, offset, bin_flag) || !read_pod(bytes, offset, s.integer_count) ||
        !read_pod(bytes, offset, s.frame_width) || !read_pod(bytes, offset, s.frame_height) ||
        !read_pod(bytes, offset, s.frame_payload_bytes) ||
        !read_pod(bytes, offset, s.target_count) || !read_pod(bytes, offset, s.confidence) ||
        !read_pod(bytes, offset, raw_q) ||
        raw_q > static_cast<std::uint8_t>(SensorDataQuality::Simulated) ||
        !read_timestamp(bytes, offset, s.event_time) ||
        !read_timestamp(bytes, offset, s.receive_time) ||
        !read_string(bytes, offset, s.unit_symbol) ||
        !read_string(bytes, offset, s.calibration_id) || !read_pod(bytes, offset, sim_flag) ||
        offset != body_end) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "Sensor sample binary payload truncated or malformed");
    }
    s.sensor_id = domain::ids::SensorId(sid);
    s.type = static_cast<UniversalSensorType>(raw_type);
    s.payload_kind = static_cast<SensorPayloadKind>(raw_pk);
    s.binary_state = (bin_flag != 0U);
    s.quality = static_cast<SensorDataQuality>(raw_q);
    s.simulated = (sim_flag != 0U);
    return s;
}

std::vector<std::uint8_t> SensorBinaryCodec::serialize_registry_snapshot(
    const std::vector<UniversalSensorDescriptor>& descriptors) {
    std::vector<std::uint8_t> body;
    const auto count = static_cast<std::uint32_t>(
        descriptors.size() <= kMaxUniversalSensors ? descriptors.size() : kMaxUniversalSensors);
    append_pod(body, count);
    for (std::uint32_t i = 0U; i < count; ++i) {
        write_descriptor_body(body, descriptors[i]);
    }
    return wrap_packet(3U, body);
}

core::Result<std::vector<UniversalSensorDescriptor>>
SensorBinaryCodec::deserialize_registry_snapshot(const std::vector<std::uint8_t>& bytes) {
    std::size_t offset = 0U;
    std::size_t body_end = 0U;
    if (!unwrap_packet(bytes, 3U, offset, body_end)) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "Sensor registry binary header/checksum invalid");
    }
    std::uint32_t count = 0U;
    if (!read_pod(bytes, offset, count) || count > kMaxUniversalSensors) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "Sensor registry binary count invalid");
    }
    std::vector<UniversalSensorDescriptor> out;
    out.reserve(count);
    for (std::uint32_t i = 0U; i < count; ++i) {
        UniversalSensorDescriptor d;
        if (!read_descriptor_body(bytes, offset, d)) {
            return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                         "Sensor registry binary entry truncated");
        }
        out.push_back(std::move(d));
    }
    if (offset != body_end) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "Sensor registry binary trailing bytes mismatch");
    }
    return out;
}

std::string SensorJsonCodec::serialize_descriptor_json(const UniversalSensorDescriptor& d) {
    std::ostringstream oss;
    oss << "{\"id\":" << d.id.value()
        << ",\"type\":\"" << to_string(d.type) << "\""
        << ",\"name\":\"" << json_escape(d.metadata.name) << "\""
        << ",\"building_id\":" << d.building_mapping.building_id.value()
        << ",\"floor_id\":" << d.building_mapping.floor_id.value()
        << ",\"zone_id\":" << d.building_mapping.zone_id.value()
        << ",\"room_id\":" << d.building_mapping.room_id.value()
        << ",\"status\":\"" << to_string(d.status) << "\""
        << ",\"health\":\"" << to_string(d.health) << "\""
        << ",\"quality\":\"" << to_string(d.quality) << "\""
        << ",\"confidence\":" << d.confidence
        << ",\"owner\":\"" << json_escape(d.owner.component) << "\""
        << ",\"samples_accepted\":" << d.statistics.samples_accepted << "}";
    return oss.str();
}

std::string SensorJsonCodec::serialize_registry_json(
    const std::vector<UniversalSensorDescriptor>& descriptors) {
    std::ostringstream oss;
    oss << "{\"schema_version\":\"1.0.0\",\"count\":" << descriptors.size() << ",\"sensors\":[";
    for (std::size_t i = 0U; i < descriptors.size(); ++i) {
        if (i > 0U) {
            oss << ',';
        }
        oss << serialize_descriptor_json(descriptors[i]);
    }
    oss << "]}";
    return oss.str();
}

} // namespace firevision::sensors
