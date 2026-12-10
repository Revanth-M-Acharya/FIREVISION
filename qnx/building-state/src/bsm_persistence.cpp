#include "firevision/building_state/bsm_persistence.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>

#include "binary_codec_helpers.hpp"

namespace firevision::building_state {

namespace {

inline constexpr std::size_t kMaxCheckpointStringBytes = 128U;

std::uint64_t fnv1a_bytes(const std::uint8_t* data, std::size_t len) noexcept {
    constexpr std::uint64_t kOffsetBasis = 14695981039346656037ULL;
    constexpr std::uint64_t kPrime = 1099511628211ULL;
    std::uint64_t hash = kOffsetBasis;
    for (std::size_t i = 0U; i < len; ++i) {
        hash ^= data[i];
        hash *= kPrime;
    }
    return hash;
}

bool append_section(std::vector<std::uint8_t>& out, const std::vector<std::uint8_t>& section) {
    if (section.empty() || out.size() + sizeof(std::uint32_t) + section.size() > kMaxCheckpointBytes) {
        return false;
    }
    detail::append_pod(out, static_cast<std::uint32_t>(section.size()));
    out.insert(out.end(), section.begin(), section.end());
    return true;
}

bool read_section(const std::vector<std::uint8_t>& data,
                  std::size_t& offset,
                  std::vector<std::uint8_t>& out_section) {
    std::uint32_t len = 0U;
    if (!detail::read_pod(data, offset, len) || len == 0U ||
        offset + static_cast<std::size_t>(len) > data.size()) {
        return false;
    }
    out_section.assign(data.begin() + static_cast<std::ptrdiff_t>(offset),
                       data.begin() + static_cast<std::ptrdiff_t>(offset + len));
    offset += static_cast<std::size_t>(len);
    return true;
}

} // namespace

std::vector<std::uint8_t> BsmCheckpointSerializer::serialize_bytes(
    const serialization::Serializable& obj) const {
    const auto* cp = dynamic_cast<const BsmCheckpoint*>(&obj);
    if (cp == nullptr || cp->world_snapshot.sensors.size() > kMaxCheckpointSensors) {
        return {};
    }

    const StaticBuildingDigitalModelSerializer static_ser;
    const DynamicBuildingStateSerializer dyn_ser;
    const EnvironmentSerializer env_ser;

    const std::vector<std::uint8_t> static_sec = static_ser.serialize_bytes(cp->static_model);
    const std::vector<std::uint8_t> dyn_sec = dyn_ser.serialize_bytes(cp->world_snapshot.dynamic_state);
    const std::vector<std::uint8_t> env_sec = env_ser.serialize_bytes(cp->world_snapshot.environment);
    if (static_sec.empty() || dyn_sec.empty() || env_sec.empty()) {
        return {};
    }

    std::vector<std::uint8_t> out;
    out.reserve(static_sec.size() + dyn_sec.size() + env_sec.size() + 256U);

    detail::append_pod(out, kBsmCheckpointMagic);
    const auto ver = cp->schema_version();
    detail::append_pod(out, ver.major);
    detail::append_pod(out, ver.minor);
    detail::append_pod(out, ver.patch);

    detail::append_pod(out, cp->world_snapshot.bsm_version);
    detail::append_pod(out, cp->world_snapshot.map_revision);
    detail::append_pod(out, cp->world_snapshot.captured_at.nanoseconds());
    detail::append_pod(out, static_cast<std::uint8_t>(cp->world_snapshot.captured_at.domain()));
    detail::append_pod(out, static_cast<std::uint8_t>(cp->world_snapshot.degraded ? 1U : 0U));
    if (!detail::append_bounded_string(out, cp->world_snapshot.degraded_reason,
                                       kMaxCheckpointStringBytes)) {
        return {};
    }
    detail::append_pod(out, cp->world_snapshot.integrity_hash);

    if (!append_section(out, static_sec) || !append_section(out, dyn_sec) ||
        !append_section(out, env_sec)) {
        return {};
    }

    detail::append_pod(out, static_cast<std::uint32_t>(cp->world_snapshot.sensors.size()));
    for (const auto& s : cp->world_snapshot.sensors) {
        detail::append_pod(out, s.id.value());
        detail::append_pod(out, static_cast<std::uint8_t>(s.type));
        detail::append_pod(out, s.floor_id.value());
        detail::append_pod(out, s.zone_id.value());
        detail::append_pod(out, s.position.x);
        detail::append_pod(out, s.position.y);
        detail::append_pod(out, s.position.z);
        if (!detail::append_bounded_string(out, s.source_id, kMaxSensorStringBytes) ||
            !detail::append_bounded_string(out, s.calibration.calibration_version,
                                           kMaxSensorStringBytes)) {
            return {};
        }
        detail::append_pod(out, static_cast<std::uint8_t>(s.provenance));
        detail::append_pod(out, static_cast<std::uint8_t>(s.health));
        detail::append_pod(out, s.calibration.calibrated_at.nanoseconds());
        detail::append_pod(out, static_cast<std::uint8_t>(s.calibration.calibrated_at.domain()));
        detail::append_pod(out, s.calibration.expires_at.nanoseconds());
        detail::append_pod(out, static_cast<std::uint8_t>(s.calibration.expires_at.domain()));
        detail::append_pod(out, s.calibration.scale_factor);
        detail::append_pod(out, s.calibration.offset);
        detail::append_pod(out, static_cast<std::uint8_t>(s.calibration.valid ? 1U : 0U));
        detail::append_pod(out, s.max_reading_age.nanoseconds());
    }

    // Append 64-bit FNV-1a checksum covering all preceding bytes.
    const std::uint64_t checksum = fnv1a_bytes(out.data(), out.size());
    detail::append_pod(out, checksum);
    if (out.size() > kMaxCheckpointBytes) {
        return {};
    }
    return out;
}

bool BsmCheckpointSerializer::deserialize_bytes(const std::vector<std::uint8_t>& data,
                                                serialization::Serializable& out_obj) const {
    auto* cp = dynamic_cast<BsmCheckpoint*>(&out_obj);
    if (cp == nullptr || data.size() > kMaxCheckpointBytes ||
        data.size() < sizeof(std::uint64_t) + sizeof(std::uint32_t)) {
        return false;
    }

    const std::size_t payload_end = data.size() - sizeof(std::uint64_t);
    std::uint64_t stored_checksum = 0U;
    std::size_t chk_off = payload_end;
    if (!detail::read_pod(data, chk_off, stored_checksum)) {
        return false;
    }
    if (fnv1a_bytes(data.data(), payload_end) != stored_checksum) {
        return false;
    }

    std::vector<std::uint8_t> payload(data.begin(), data.begin() + static_cast<std::ptrdiff_t>(payload_end));
    std::size_t offset = 0U;

    std::uint32_t magic = 0U;
    serialization::ContractVersion ver{};
    if (!detail::read_pod(payload, offset, magic) || magic != kBsmCheckpointMagic) {
        return false;
    }
    if (!detail::read_pod(payload, offset, ver.major) ||
        !detail::read_pod(payload, offset, ver.minor) ||
        !detail::read_pod(payload, offset, ver.patch) ||
        !ver.is_forward_compatible_with(kBsmCheckpointContractVersion)) {
        return false;
    }

    BsmCheckpoint parsed;
    std::uint64_t cap_ns = 0U;
    std::uint8_t cap_dom = 0U;
    std::uint8_t deg = 0U;
    if (!detail::read_pod(payload, offset, parsed.world_snapshot.bsm_version) ||
        !detail::read_pod(payload, offset, parsed.world_snapshot.map_revision) ||
        !detail::read_pod(payload, offset, cap_ns) ||
        !detail::read_pod(payload, offset, cap_dom) ||
        cap_dom > static_cast<std::uint8_t>(time::ClockDomain::System) ||
        !detail::read_pod(payload, offset, deg) ||
        !detail::read_bounded_string(payload, offset, parsed.world_snapshot.degraded_reason,
                                     kMaxCheckpointStringBytes) ||
        !detail::read_pod(payload, offset, parsed.world_snapshot.integrity_hash)) {
        return false;
    }
    parsed.world_snapshot.captured_at =
        time::Timestamp(cap_ns, static_cast<time::ClockDomain>(cap_dom));
    parsed.world_snapshot.degraded = (deg != 0U);

    std::vector<std::uint8_t> static_sec;
    std::vector<std::uint8_t> dyn_sec;
    std::vector<std::uint8_t> env_sec;
    if (!read_section(payload, offset, static_sec) ||
        !read_section(payload, offset, dyn_sec) ||
        !read_section(payload, offset, env_sec)) {
        return false;
    }

    const StaticBuildingDigitalModelSerializer static_ser;
    const DynamicBuildingStateSerializer dyn_ser;
    const EnvironmentSerializer env_ser;

    if (!static_ser.deserialize_bytes(static_sec, parsed.static_model) ||
        !dyn_ser.deserialize_bytes(dyn_sec, parsed.world_snapshot.dynamic_state) ||
        !env_ser.deserialize_bytes(env_sec, parsed.world_snapshot.environment)) {
        return false;
    }
    parsed.world_snapshot.building_id = parsed.static_model.model().identity.id;
    parsed.world_snapshot.static_model = parsed.static_model.model();

    std::uint32_t s_cnt = 0U;
    if (!detail::read_pod(payload, offset, s_cnt) || s_cnt > kMaxCheckpointSensors) {
        return false;
    }
    parsed.world_snapshot.sensors.reserve(s_cnt);
    for (std::uint32_t i = 0U; i < s_cnt; ++i) {
        SensorRegistrationRecord s;
        std::uint64_t sid = 0U;
        std::uint8_t type_raw = 0U;
        std::uint64_t fid = 0U;
        std::uint64_t zid = 0U;
        std::uint8_t prov_raw = 0U;
        std::uint8_t health_raw = 0U;
        std::uint64_t cal_ns = 0U;
        std::uint8_t cal_dom = 0U;
        std::uint64_t exp_ns = 0U;
        std::uint8_t exp_dom = 0U;
        std::uint8_t cal_valid = 0U;
        std::int64_t age_ns = 0;

        if (!detail::read_pod(payload, offset, sid) ||
            !detail::read_pod(payload, offset, type_raw) ||
            type_raw > static_cast<std::uint8_t>(SensorType::MotionSensor) ||
            !detail::read_pod(payload, offset, fid) ||
            !detail::read_pod(payload, offset, zid) ||
            !detail::read_pod(payload, offset, s.position.x) ||
            !detail::read_pod(payload, offset, s.position.y) ||
            !detail::read_pod(payload, offset, s.position.z) ||
            !detail::read_bounded_string(payload, offset, s.source_id, kMaxSensorStringBytes) ||
            !detail::read_bounded_string(payload, offset, s.calibration.calibration_version,
                                         kMaxSensorStringBytes) ||
            !detail::read_pod(payload, offset, prov_raw) ||
            prov_raw > static_cast<std::uint8_t>(ProvenanceKind::SyntheticDemo) ||
            !detail::read_pod(payload, offset, health_raw) ||
            health_raw > static_cast<std::uint8_t>(SensorHealthStatus::Uncalibrated) ||
            !detail::read_pod(payload, offset, cal_ns) ||
            !detail::read_pod(payload, offset, cal_dom) ||
            cal_dom > static_cast<std::uint8_t>(time::ClockDomain::System) ||
            !detail::read_pod(payload, offset, exp_ns) ||
            !detail::read_pod(payload, offset, exp_dom) ||
            exp_dom > static_cast<std::uint8_t>(time::ClockDomain::System) ||
            !detail::read_pod(payload, offset, s.calibration.scale_factor) ||
            !detail::read_pod(payload, offset, s.calibration.offset) ||
            !detail::read_pod(payload, offset, cal_valid) ||
            !detail::read_pod(payload, offset, age_ns)) {
            return false;
        }
        s.id = domain::ids::SensorId(sid);
        s.type = static_cast<SensorType>(type_raw);
        s.floor_id = domain::ids::FloorId(fid);
        s.zone_id = domain::ids::ZoneId(zid);
        s.provenance = static_cast<ProvenanceKind>(prov_raw);
        s.health = static_cast<SensorHealthStatus>(health_raw);
        s.calibration.calibrated_at =
            time::Timestamp(cal_ns, static_cast<time::ClockDomain>(cal_dom));
        s.calibration.expires_at =
            time::Timestamp(exp_ns, static_cast<time::ClockDomain>(exp_dom));
        s.calibration.valid = (cal_valid != 0U);
        s.max_reading_age = time::Duration::from_nanoseconds(age_ns);
        parsed.world_snapshot.sensors.push_back(std::move(s));
    }

    if (ver.minor == kBsmCheckpointContractVersion.minor && offset != payload.size()) {
        return false;
    }

    *cp = std::move(parsed);
    return true;
}

BsmCheckpointFileStore::BsmCheckpointFileStore(std::size_t max_bytes) noexcept
    : max_bytes_(max_bytes) {}

core::Status BsmCheckpointFileStore::save(const std::string& file_path,
                                          const BsmCheckpoint& checkpoint) const {
    if (file_path.empty()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Checkpoint file path must be non-empty");
    }
    const BsmCheckpointSerializer serializer;
    const std::vector<std::uint8_t> bytes = serializer.serialize_bytes(checkpoint);
    if (bytes.empty() || bytes.size() > max_bytes_) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Checkpoint serialization failed or exceeded max_bytes");
    }

    const std::filesystem::path target_path(file_path);
    std::filesystem::path tmp_path(target_path);
    tmp_path += ".tmp";
    {
        std::ofstream ofs(tmp_path, std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) {
            return core::Status::failure(core::ErrorCode::InternalError,
                                         "Failed to open temp checkpoint file: " +
                                             tmp_path.generic_string());
        }
        ofs.write(reinterpret_cast<const char*>(bytes.data()),
                  static_cast<std::streamsize>(bytes.size()));
        ofs.flush();
        if (!ofs.good()) {
            ofs.close();
            std::error_code ec;
            (void)std::filesystem::remove(tmp_path, ec);
            return core::Status::failure(core::ErrorCode::InternalError,
                                         "Failed writing checkpoint payload");
        }
    }

    std::error_code rename_ec;
    std::filesystem::rename(tmp_path, target_path, rename_ec);
    if (rename_ec) {
        std::error_code rm_ec;
        (void)std::filesystem::remove(tmp_path, rm_ec);
        return core::Status::failure(core::ErrorCode::InternalError,
                                     "Failed atomic rename of checkpoint file");
    }
    return core::Status::success();
}

core::Result<BsmCheckpoint> BsmCheckpointFileStore::load(const std::string& file_path) const {
    if (file_path.empty()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Checkpoint file path must be non-empty");
    }
    const std::filesystem::path target_path(file_path);
    std::ifstream ifs(target_path, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) {
        return core::Status::failure(core::ErrorCode::NotFound,
                                     "Checkpoint file not found: " + target_path.generic_string());
    }
    const std::ifstream::pos_type end_pos = ifs.tellg();
    if (end_pos <= 0 || static_cast<std::size_t>(end_pos) > max_bytes_) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Checkpoint file empty or exceeds max_bytes");
    }
    const auto byte_count = static_cast<std::size_t>(end_pos);
    ifs.seekg(0, std::ios::beg);

    std::vector<std::uint8_t> bytes(byte_count);
    ifs.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(byte_count));
    if (!ifs.good()) {
        return core::Status::failure(core::ErrorCode::InternalError,
                                     "Failed reading checkpoint file");
    }

    const BsmCheckpointSerializer serializer;
    BsmCheckpoint out;
    if (!serializer.deserialize_bytes(bytes, out)) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "Checkpoint integrity/schema verification failed");
    }
    return out;
}

} // namespace firevision::building_state
