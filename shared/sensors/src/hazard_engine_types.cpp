#include "firevision/sensors/hazard_engine_types.hpp"

#include <cstring>
#include <iomanip>
#include <sstream>
#include <utility>

namespace firevision::sensors {

namespace {

template <typename T>
void copy_vector_bounded(std::vector<T>& dst, const std::vector<T>& src) {
    dst.clear();
    const std::size_t n = src.size();
    if (n > 0U && n <= dst.max_size()) {
        dst.reserve(n);
        for (std::size_t i = 0U; i < n; ++i) {
            dst.push_back(src[i]);
        }
    }
}

std::uint64_t fnv1a_haz(const std::uint8_t* data, std::size_t len) noexcept {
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
void put_pod(std::vector<std::uint8_t>& out, const T& val) {
    const auto* p = reinterpret_cast<const std::uint8_t*>(&val);
    out.insert(out.end(), p, p + sizeof(T));
}

template <typename T>
bool get_pod(const std::vector<std::uint8_t>& in, std::size_t& off, T& out) noexcept {
    if (off + sizeof(T) > in.size()) {
        return false;
    }
    std::memcpy(&out, in.data() + off, sizeof(T));
    off += sizeof(T);
    return true;
}

void put_str(std::vector<std::uint8_t>& out, const std::string& s) {
    const std::uint32_t n = static_cast<std::uint32_t>(s.size() <= 512U ? s.size() : 512U);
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

bool RoomHazardInput::operator==(const RoomHazardInput& other) const noexcept {
    return building_id == other.building_id && floor_id == other.floor_id &&
           zone_id == other.zone_id && room_id == other.room_id && label == other.label &&
           material_class == other.material_class && floor_area_sqm == other.floor_area_sqm &&
           ceiling_height_m == other.ceiling_height_m &&
           refuge_or_stair == other.refuge_or_stair && temperature_k == other.temperature_k &&
           smoke_density == other.smoke_density && co_ppm == other.co_ppm &&
           gas_ppm == other.gas_ppm && heat_flux_kw_m2 == other.heat_flux_kw_m2 &&
           water_flow_l_per_min == other.water_flow_l_per_min &&
           water_depth_m == other.water_depth_m &&
           pressure_delta_pa == other.pressure_delta_pa &&
           electrical_power_w == other.electrical_power_w &&
           power_faulted == other.power_faulted && ups_percent == other.ups_percent &&
           sprinkler_active == other.sprinkler_active && egress_blocked == other.egress_blocked &&
           fusion_fire_probability == other.fusion_fire_probability &&
           fusion_confidence == other.fusion_confidence &&
           predicted_temperature_k == other.predicted_temperature_k &&
           predicted_smoke_density == other.predicted_smoke_density &&
           predicted_heat_flux_kw_m2 == other.predicted_heat_flux_kw_m2 &&
           flashover_risk == other.flashover_risk &&
           fire_arrival_time_s == other.fire_arrival_time_s &&
           occupant_count == other.occupant_count &&
           vulnerable_occupants == other.vulnerable_occupants &&
           stalled_or_trapped == other.stalled_or_trapped &&
           firefighter_count == other.firefighter_count &&
           max_occupant_priority == other.max_occupant_priority;
}

bool RoomHazardAssessment::operator==(const RoomHazardAssessment& other) const noexcept {
    return building_id == other.building_id && floor_id == other.floor_id &&
           zone_id == other.zone_id && room_id == other.room_id && label == other.label &&
           assessed_at == other.assessed_at && heat_score == other.heat_score &&
           smoke_score == other.smoke_score && co_score == other.co_score &&
           visibility_m == other.visibility_m &&
           visibility_risk_score == other.visibility_risk_score &&
           collapse_risk == other.collapse_risk && electrical_risk == other.electrical_risk &&
           explosion_risk == other.explosion_risk && water_risk == other.water_risk &&
           occupancy_risk == other.occupancy_risk && firefighter_risk == other.firefighter_risk &&
           hazard_score == other.hazard_score && safety_score == other.safety_score &&
           evacuation_score == other.evacuation_score && severity == other.severity &&
           tenable == other.tenable && confidence == other.confidence &&
           dominant_threat == other.dominant_threat && summary == other.summary;
}

BuildingHazardSnapshot::BuildingHazardSnapshot(const BuildingHazardSnapshot& other)
    : building_id(other.building_id),
      assessed_at(other.assessed_at),
      snapshot_sequence(other.snapshot_sequence),
      highest_hazard_room_id(other.highest_hazard_room_id),
      highest_evacuation_room_id(other.highest_evacuation_room_id),
      max_hazard_score(other.max_hazard_score),
      min_safety_score(other.min_safety_score),
      max_evacuation_score(other.max_evacuation_score),
      unsafe_room_count(other.unsafe_room_count),
      critical_room_count(other.critical_room_count),
      summary(other.summary) {
    copy_vector_bounded(room_assessments, other.room_assessments);
}

BuildingHazardSnapshot& BuildingHazardSnapshot::operator=(const BuildingHazardSnapshot& other) {
    if (this == &other) {
        return *this;
    }
    BuildingHazardSnapshot copy(other);
    *this = std::move(copy);
    return *this;
}

const RoomHazardAssessment* BuildingHazardSnapshot::find_room(
    domain::ids::RoomId room_id) const noexcept {
    for (const auto& r : room_assessments) {
        if (r.room_id == room_id) {
            return &r;
        }
    }
    return nullptr;
}

bool BuildingHazardSnapshot::operator==(const BuildingHazardSnapshot& other) const noexcept {
    return building_id == other.building_id && assessed_at == other.assessed_at &&
           snapshot_sequence == other.snapshot_sequence &&
           highest_hazard_room_id == other.highest_hazard_room_id &&
           highest_evacuation_room_id == other.highest_evacuation_room_id &&
           max_hazard_score == other.max_hazard_score &&
           min_safety_score == other.min_safety_score &&
           max_evacuation_score == other.max_evacuation_score &&
           unsafe_room_count == other.unsafe_room_count &&
           critical_room_count == other.critical_room_count &&
           room_assessments == other.room_assessments && summary == other.summary;
}

std::vector<std::uint8_t> HazardBinaryCodec::serialize_snapshot(const BuildingHazardSnapshot& s) {
    std::vector<std::uint8_t> out;
    out.reserve(512U);
    put_pod(out, kHazardEngineMagic);
    put_pod(out, kHazardEngineContractVersion.major);
    put_pod(out, kHazardEngineContractVersion.minor);
    put_pod(out, kHazardEngineContractVersion.patch);

    put_pod(out, s.building_id.value());
    put_ts(out, s.assessed_at);
    put_pod(out, s.snapshot_sequence);
    put_pod(out, s.highest_hazard_room_id.value());
    put_pod(out, s.highest_evacuation_room_id.value());
    put_pod(out, s.max_hazard_score);
    put_pod(out, s.min_safety_score);
    put_pod(out, s.max_evacuation_score);
    put_pod(out, static_cast<std::uint32_t>(s.unsafe_room_count));
    put_pod(out, static_cast<std::uint32_t>(s.critical_room_count));
    put_str(out, s.summary);

    put_pod(out, static_cast<std::uint32_t>(s.room_assessments.size()));
    for (const auto& r : s.room_assessments) {
        put_pod(out, r.building_id.value());
        put_pod(out, r.floor_id.value());
        put_pod(out, r.zone_id.value());
        put_pod(out, r.room_id.value());
        put_str(out, r.label);
        put_ts(out, r.assessed_at);
        put_pod(out, r.heat_score);
        put_pod(out, r.smoke_score);
        put_pod(out, r.co_score);
        put_pod(out, r.visibility_m);
        put_pod(out, r.visibility_risk_score);
        put_pod(out, r.collapse_risk);
        put_pod(out, r.electrical_risk);
        put_pod(out, r.explosion_risk);
        put_pod(out, r.water_risk);
        put_pod(out, r.occupancy_risk);
        put_pod(out, r.firefighter_risk);
        put_pod(out, r.hazard_score);
        put_pod(out, r.safety_score);
        put_pod(out, r.evacuation_score);
        put_pod(out, static_cast<std::uint8_t>(r.severity));
        put_pod(out, static_cast<std::uint8_t>(r.tenable ? 1U : 0U));
        put_pod(out, r.confidence);
        put_str(out, r.dominant_threat);
        put_str(out, r.summary);
    }

    const std::uint64_t csum = fnv1a_haz(out.data(), out.size());
    put_pod(out, csum);
    return out;
}

core::Result<BuildingHazardSnapshot> HazardBinaryCodec::deserialize_snapshot(
    const std::vector<std::uint8_t>& bytes) {
    if (bytes.size() < sizeof(std::uint32_t) + sizeof(std::uint64_t)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Hazard snapshot frame truncated");
    }
    const std::size_t payload_end = bytes.size() - sizeof(std::uint64_t);
    std::uint64_t stored = 0U;
    std::memcpy(&stored, bytes.data() + payload_end, sizeof(std::uint64_t));
    if (fnv1a_haz(bytes.data(), payload_end) != stored) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Hazard snapshot checksum mismatch");
    }

    const std::vector<std::uint8_t> body(
        bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(payload_end));
    std::size_t off = 0U;
    std::uint32_t magic = 0U;
    std::uint16_t maj = 0U;
    std::uint16_t min = 0U;
    std::uint16_t pat = 0U;
    if (!get_pod(body, off, magic) || magic != kHazardEngineMagic ||
        !get_pod(body, off, maj) || !get_pod(body, off, min) || !get_pod(body, off, pat) ||
        maj != kHazardEngineContractVersion.major) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid hazard snapshot magic/version");
    }

    BuildingHazardSnapshot s;
    std::uint64_t b = 0U;
    std::uint64_t h_rm = 0U;
    std::uint64_t e_rm = 0U;
    std::uint32_t u_cnt = 0U;
    std::uint32_t c_cnt = 0U;
    std::uint32_t r_cnt = 0U;
    if (!get_pod(body, off, b) || !get_ts(body, off, s.assessed_at) ||
        !get_pod(body, off, s.snapshot_sequence) || !get_pod(body, off, h_rm) ||
        !get_pod(body, off, e_rm) || !get_pod(body, off, s.max_hazard_score) ||
        !get_pod(body, off, s.min_safety_score) || !get_pod(body, off, s.max_evacuation_score) ||
        !get_pod(body, off, u_cnt) || !get_pod(body, off, c_cnt) || !get_str(body, off, s.summary) ||
        !get_pod(body, off, r_cnt) || r_cnt > 16384U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Truncated hazard snapshot header");
    }
    s.building_id = domain::ids::BuildingId(b);
    s.highest_hazard_room_id = domain::ids::RoomId(h_rm);
    s.highest_evacuation_room_id = domain::ids::RoomId(e_rm);
    s.unsafe_room_count = u_cnt;
    s.critical_room_count = c_cnt;

    s.room_assessments.reserve(r_cnt);
    for (std::uint32_t i = 0U; i < r_cnt; ++i) {
        RoomHazardAssessment r;
        std::uint64_t rb = 0U;
        std::uint64_t rf = 0U;
        std::uint64_t rz = 0U;
        std::uint64_t rr = 0U;
        std::uint8_t sev = 0U;
        std::uint8_t ten = 0U;
        if (!get_pod(body, off, rb) || !get_pod(body, off, rf) || !get_pod(body, off, rz) ||
            !get_pod(body, off, rr) || !get_str(body, off, r.label) ||
            !get_ts(body, off, r.assessed_at) || !get_pod(body, off, r.heat_score) ||
            !get_pod(body, off, r.smoke_score) || !get_pod(body, off, r.co_score) ||
            !get_pod(body, off, r.visibility_m) || !get_pod(body, off, r.visibility_risk_score) ||
            !get_pod(body, off, r.collapse_risk) || !get_pod(body, off, r.electrical_risk) ||
            !get_pod(body, off, r.explosion_risk) || !get_pod(body, off, r.water_risk) ||
            !get_pod(body, off, r.occupancy_risk) || !get_pod(body, off, r.firefighter_risk) ||
            !get_pod(body, off, r.hazard_score) || !get_pod(body, off, r.safety_score) ||
            !get_pod(body, off, r.evacuation_score) || !get_pod(body, off, sev) ||
            !get_pod(body, off, ten) || !get_pod(body, off, r.confidence) ||
            !get_str(body, off, r.dominant_threat) || !get_str(body, off, r.summary)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Truncated room hazard assessment");
        }
        r.building_id = domain::ids::BuildingId(rb);
        r.floor_id = domain::ids::FloorId(rf);
        r.zone_id = domain::ids::ZoneId(rz);
        r.room_id = domain::ids::RoomId(rr);
        r.severity = static_cast<RoomHazardSeverity>(sev);
        r.tenable = (ten != 0U);
        s.room_assessments.push_back(std::move(r));
    }

    if (off != body.size()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Trailing bytes in hazard snapshot");
    }
    return s;
}

std::string HazardBinaryCodec::to_json(const BuildingHazardSnapshot& s) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(4);
    oss << "{\"building_id\":" << s.building_id.value()
        << ",\"sequence\":" << s.snapshot_sequence
        << ",\"max_hazard_score\":" << s.max_hazard_score
        << ",\"min_safety_score\":" << s.min_safety_score
        << ",\"max_evacuation_score\":" << s.max_evacuation_score
        << ",\"unsafe_rooms\":" << s.unsafe_room_count
        << ",\"rooms\":[";
    for (std::size_t i = 0U; i < s.room_assessments.size(); ++i) {
        if (i > 0U) {
            oss << ",";
        }
        const auto& r = s.room_assessments[i];
        oss << "{\"room_id\":" << r.room_id.value()
            << ",\"heat\":" << r.heat_score
            << ",\"smoke\":" << r.smoke_score
            << ",\"co\":" << r.co_score
            << ",\"visibility_m\":" << r.visibility_m
            << ",\"collapse\":" << r.collapse_risk
            << ",\"electrical\":" << r.electrical_risk
            << ",\"explosion\":" << r.explosion_risk
            << ",\"water\":" << r.water_risk
            << ",\"occupancy_risk\":" << r.occupancy_risk
            << ",\"firefighter_risk\":" << r.firefighter_risk
            << ",\"hazard\":" << r.hazard_score
            << ",\"safety\":" << r.safety_score
            << ",\"evacuation\":" << r.evacuation_score
            << ",\"severity\":\"" << to_string(r.severity) << "\""
            << "}";
    }
    oss << "]}";
    return oss.str();
}

} // namespace firevision::sensors
