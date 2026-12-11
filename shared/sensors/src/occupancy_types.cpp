#include "firevision/sensors/occupancy_types.hpp"

#include <cmath>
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

std::uint64_t fnv1a_occ(const std::uint8_t* data, std::size_t len) noexcept {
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

void put_pt(std::vector<std::uint8_t>& out, const geometry::Point3D& p) {
    put_pod(out, p.x);
    put_pod(out, p.y);
    put_pod(out, p.z);
}

bool get_pt(const std::vector<std::uint8_t>& in,
            std::size_t& off,
            geometry::Point3D& p) noexcept {
    return get_pod(in, off, p.x) && get_pod(in, off, p.y) && get_pod(in, off, p.z);
}

} // namespace

double Velocity3D::speed_m_per_s() const noexcept {
    return std::sqrt(vx_m_per_s * vx_m_per_s + vy_m_per_s * vy_m_per_s +
                     vz_m_per_s * vz_m_per_s);
}

double Velocity3D::horizontal_speed_m_per_s() const noexcept {
    return std::sqrt(vx_m_per_s * vx_m_per_s + vy_m_per_s * vy_m_per_s);
}

double Velocity3D::heading_deg() const noexcept {
    if (horizontal_speed_m_per_s() < 1e-6) {
        return 0.0;
    }
    constexpr double kRadToDeg = 57.29577951308232;
    double deg = std::atan2(vy_m_per_s, vx_m_per_s) * kRadToDeg;
    if (deg < 0.0) {
        deg += 360.0;
    }
    return deg;
}

bool TrackedTrajectorySample::operator==(const TrackedTrajectorySample& other) const noexcept {
    return timestamp == other.timestamp && position == other.position &&
           velocity == other.velocity && speed_m_per_s == other.speed_m_per_s &&
           floor_id == other.floor_id && zone_id == other.zone_id &&
           room_id == other.room_id && confidence == other.confidence &&
           source_sensor_id == other.source_sensor_id &&
           movement_state == other.movement_state;
}

bool PredictedTrajectoryPoint::operator==(const PredictedTrajectoryPoint& other) const noexcept {
    return horizon_s == other.horizon_s && predicted_position == other.predicted_position &&
           estimated_floor_id == other.estimated_floor_id &&
           confidence == other.confidence && uncertainty_radius_m == other.uncertainty_radius_m;
}

bool ExitTarget::operator==(const ExitTarget& other) const noexcept {
    return exit_id == other.exit_id && floor_id == other.floor_id &&
           position == other.position && label == other.label && passable == other.passable;
}

TrackedEntityRecord::TrackedEntityRecord(const TrackedEntityRecord& other)
    : track_id(other.track_id),
      role(other.role),
      group_count(other.group_count),
      callsign_or_label(other.callsign_or_label),
      building_id(other.building_id),
      floor_id(other.floor_id),
      zone_id(other.zone_id),
      room_id(other.room_id),
      current_position(other.current_position),
      velocity(other.velocity),
      speed_m_per_s(other.speed_m_per_s),
      heading_deg(other.heading_deg),
      distance_traveled_m(other.distance_traveled_m),
      movement_state(other.movement_state),
      confidence(other.confidence),
      first_seen_at(other.first_seen_at),
      last_seen_at(other.last_seen_at),
      last_source_sensor_id(other.last_source_sensor_id),
      stale(other.stale),
      evacuated(other.evacuated),
      requires_assistance(other.requires_assistance),
      simulated(other.simulated),
      destination_room_id(other.destination_room_id),
      destination_exit_id(other.destination_exit_id),
      destination_position(other.destination_position),
      destination_label(other.destination_label),
      estimated_eta_s(other.estimated_eta_s),
      evacuation_priority_score(other.evacuation_priority_score) {
    copy_vector_bounded(history, other.history);
    copy_vector_bounded(predicted_positions, other.predicted_positions);
}

TrackedEntityRecord& TrackedEntityRecord::operator=(const TrackedEntityRecord& other) {
    if (this == &other) {
        return *this;
    }
    TrackedEntityRecord copy(other);
    *this = std::move(copy);
    return *this;
}

bool TrackedEntityRecord::operator==(const TrackedEntityRecord& other) const noexcept {
    return track_id == other.track_id && role == other.role && group_count == other.group_count &&
           callsign_or_label == other.callsign_or_label && building_id == other.building_id &&
           floor_id == other.floor_id && zone_id == other.zone_id && room_id == other.room_id &&
           current_position == other.current_position && velocity == other.velocity &&
           speed_m_per_s == other.speed_m_per_s && heading_deg == other.heading_deg &&
           distance_traveled_m == other.distance_traveled_m &&
           movement_state == other.movement_state && confidence == other.confidence &&
           first_seen_at == other.first_seen_at && last_seen_at == other.last_seen_at &&
           last_source_sensor_id == other.last_source_sensor_id && stale == other.stale &&
           evacuated == other.evacuated && requires_assistance == other.requires_assistance &&
           simulated == other.simulated && destination_room_id == other.destination_room_id &&
           destination_exit_id == other.destination_exit_id &&
           destination_position == other.destination_position &&
           destination_label == other.destination_label &&
           estimated_eta_s == other.estimated_eta_s &&
           evacuation_priority_score == other.evacuation_priority_score &&
           history == other.history && predicted_positions == other.predicted_positions;
}

bool ZoneOccupancySnapshot::operator==(const ZoneOccupancySnapshot& other) const noexcept {
    return building_id == other.building_id && floor_id == other.floor_id &&
           zone_id == other.zone_id && room_id == other.room_id &&
           total_people == other.total_people && firefighters == other.firefighters &&
           visitors == other.visitors && disabled == other.disabled && children == other.children &&
           patients == other.patients && security == other.security &&
           maintenance == other.maintenance && moving_count == other.moving_count &&
           stalled_or_trapped == other.stalled_or_trapped &&
           max_evacuation_priority == other.max_evacuation_priority &&
           average_confidence == other.average_confidence;
}

OccupancyIntelligenceSnapshot::OccupancyIntelligenceSnapshot(
    const OccupancyIntelligenceSnapshot& other)
    : captured_at(other.captured_at),
      snapshot_sequence(other.snapshot_sequence),
      total_active_occupants(other.total_active_occupants),
      total_firefighters(other.total_firefighters),
      vulnerable_count(other.vulnerable_count),
      stalled_or_trapped_count(other.stalled_or_trapped_count),
      summary(other.summary) {
    copy_vector_bounded(tracks, other.tracks);
    copy_vector_bounded(zone_summaries, other.zone_summaries);
}

OccupancyIntelligenceSnapshot& OccupancyIntelligenceSnapshot::operator=(
    const OccupancyIntelligenceSnapshot& other) {
    if (this == &other) {
        return *this;
    }
    OccupancyIntelligenceSnapshot copy(other);
    *this = std::move(copy);
    return *this;
}

const TrackedEntityRecord* OccupancyIntelligenceSnapshot::find_track(
    std::uint64_t track_id) const noexcept {
    for (const auto& t : tracks) {
        if (t.track_id == track_id) {
            return &t;
        }
    }
    return nullptr;
}

std::uint32_t OccupancyIntelligenceSnapshot::count_by_role(
    TrackedPersonRole role) const noexcept {
    std::uint32_t total = 0U;
    for (const auto& t : tracks) {
        if (!t.evacuated && t.role == role) {
            total += t.group_count;
        }
    }
    return total;
}

bool OccupancyIntelligenceSnapshot::operator==(
    const OccupancyIntelligenceSnapshot& other) const noexcept {
    return captured_at == other.captured_at && snapshot_sequence == other.snapshot_sequence &&
           total_active_occupants == other.total_active_occupants &&
           total_firefighters == other.total_firefighters &&
           vulnerable_count == other.vulnerable_count &&
           stalled_or_trapped_count == other.stalled_or_trapped_count &&
           tracks == other.tracks && zone_summaries == other.zone_summaries &&
           summary == other.summary;
}

std::vector<std::uint8_t> OccupancyBinaryCodec::serialize_snapshot(
    const OccupancyIntelligenceSnapshot& s) {
    std::vector<std::uint8_t> out;
    out.reserve(512U);
    put_pod(out, kOccupancyIntelligenceMagic);
    put_pod(out, kOccupancyIntelligenceVersion.major);
    put_pod(out, kOccupancyIntelligenceVersion.minor);
    put_pod(out, kOccupancyIntelligenceVersion.patch);

    put_ts(out, s.captured_at);
    put_pod(out, s.snapshot_sequence);
    put_pod(out, s.total_active_occupants);
    put_pod(out, s.total_firefighters);
    put_pod(out, s.vulnerable_count);
    put_pod(out, s.stalled_or_trapped_count);
    put_str(out, s.summary);

    put_pod(out, static_cast<std::uint32_t>(s.tracks.size()));
    for (const auto& t : s.tracks) {
        put_pod(out, t.track_id);
        put_pod(out, static_cast<std::uint8_t>(t.role));
        put_pod(out, t.group_count);
        put_str(out, t.callsign_or_label);
        put_pod(out, t.building_id.value());
        put_pod(out, t.floor_id.value());
        put_pod(out, t.zone_id.value());
        put_pod(out, t.room_id.value());
        put_pt(out, t.current_position);
        put_pod(out, t.velocity.vx_m_per_s);
        put_pod(out, t.velocity.vy_m_per_s);
        put_pod(out, t.velocity.vz_m_per_s);
        put_pod(out, t.speed_m_per_s);
        put_pod(out, t.heading_deg);
        put_pod(out, t.distance_traveled_m);
        put_pod(out, static_cast<std::uint8_t>(t.movement_state));
        put_pod(out, t.confidence);
        put_ts(out, t.first_seen_at);
        put_ts(out, t.last_seen_at);
        put_pod(out, t.last_source_sensor_id.value());
        put_pod(out, static_cast<std::uint8_t>(t.stale ? 1U : 0U));
        put_pod(out, static_cast<std::uint8_t>(t.evacuated ? 1U : 0U));
        put_pod(out, static_cast<std::uint8_t>(t.requires_assistance ? 1U : 0U));
        put_pod(out, static_cast<std::uint8_t>(t.simulated ? 1U : 0U));
        put_pod(out, t.destination_room_id.value());
        put_pod(out, t.destination_exit_id.value());
        put_pod(out, static_cast<std::uint8_t>(t.destination_position.has_value() ? 1U : 0U));
        put_pt(out, t.destination_position.has_value() ? *t.destination_position : geometry::Point3D{});
        put_str(out, t.destination_label);
        put_pod(out, static_cast<std::uint8_t>(t.estimated_eta_s.has_value() ? 1U : 0U));
        put_pod(out, t.estimated_eta_s.has_value() ? *t.estimated_eta_s : 0.0);
        put_pod(out, t.evacuation_priority_score);

        put_pod(out, static_cast<std::uint32_t>(t.history.size()));
        for (const auto& h : t.history) {
            put_ts(out, h.timestamp);
            put_pt(out, h.position);
            put_pod(out, h.velocity.vx_m_per_s);
            put_pod(out, h.velocity.vy_m_per_s);
            put_pod(out, h.velocity.vz_m_per_s);
            put_pod(out, h.speed_m_per_s);
            put_pod(out, h.floor_id.value());
            put_pod(out, h.zone_id.value());
            put_pod(out, h.room_id.value());
            put_pod(out, h.confidence);
            put_pod(out, h.source_sensor_id.value());
            put_pod(out, static_cast<std::uint8_t>(h.movement_state));
        }

        put_pod(out, static_cast<std::uint32_t>(t.predicted_positions.size()));
        for (const auto& p : t.predicted_positions) {
            put_pod(out, p.horizon_s);
            put_pt(out, p.predicted_position);
            put_pod(out, p.estimated_floor_id.value());
            put_pod(out, p.confidence);
            put_pod(out, p.uncertainty_radius_m);
        }
    }

    put_pod(out, static_cast<std::uint32_t>(s.zone_summaries.size()));
    for (const auto& z : s.zone_summaries) {
        put_pod(out, z.building_id.value());
        put_pod(out, z.floor_id.value());
        put_pod(out, z.zone_id.value());
        put_pod(out, z.room_id.value());
        put_pod(out, z.total_people);
        put_pod(out, z.firefighters);
        put_pod(out, z.visitors);
        put_pod(out, z.disabled);
        put_pod(out, z.children);
        put_pod(out, z.patients);
        put_pod(out, z.security);
        put_pod(out, z.maintenance);
        put_pod(out, z.moving_count);
        put_pod(out, z.stalled_or_trapped);
        put_pod(out, z.max_evacuation_priority);
        put_pod(out, z.average_confidence);
    }

    const std::uint64_t csum = fnv1a_occ(out.data(), out.size());
    put_pod(out, csum);
    return out;
}

core::Result<OccupancyIntelligenceSnapshot> OccupancyBinaryCodec::deserialize_snapshot(
    const std::vector<std::uint8_t>& bytes) {
    if (bytes.size() < sizeof(std::uint32_t) + sizeof(std::uint64_t)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Occupancy snapshot truncated");
    }
    const std::size_t payload_end = bytes.size() - sizeof(std::uint64_t);
    std::uint64_t stored = 0U;
    std::memcpy(&stored, bytes.data() + payload_end, sizeof(std::uint64_t));
    if (fnv1a_occ(bytes.data(), payload_end) != stored) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Occupancy snapshot checksum mismatch");
    }

    const std::vector<std::uint8_t> body(
        bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(payload_end));
    std::size_t off = 0U;
    std::uint32_t magic = 0U;
    std::uint16_t maj = 0U;
    std::uint16_t min = 0U;
    std::uint16_t pat = 0U;
    if (!get_pod(body, off, magic) || magic != kOccupancyIntelligenceMagic ||
        !get_pod(body, off, maj) || !get_pod(body, off, min) || !get_pod(body, off, pat) ||
        maj != kOccupancyIntelligenceVersion.major) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid occupancy magic/version");
    }

    OccupancyIntelligenceSnapshot s;
    std::uint32_t track_n = 0U;
    if (!get_ts(body, off, s.captured_at) || !get_pod(body, off, s.snapshot_sequence) ||
        !get_pod(body, off, s.total_active_occupants) ||
        !get_pod(body, off, s.total_firefighters) ||
        !get_pod(body, off, s.vulnerable_count) ||
        !get_pod(body, off, s.stalled_or_trapped_count) ||
        !get_str(body, off, s.summary) ||
        !get_pod(body, off, track_n) || track_n > 65536U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Truncated occupancy header");
    }

    s.tracks.reserve(track_n);
    for (std::uint32_t ti = 0U; ti < track_n; ++ti) {
        TrackedEntityRecord t;
        std::uint8_t r_u8 = 0U;
        std::uint64_t b = 0U;
        std::uint64_t f = 0U;
        std::uint64_t z = 0U;
        std::uint64_t rm = 0U;
        std::uint8_t mv_u8 = 0U;
        std::uint64_t sid = 0U;
        std::uint8_t st_b = 0U;
        std::uint8_t ev_b = 0U;
        std::uint8_t ast_b = 0U;
        std::uint8_t sim_b = 0U;
        std::uint64_t d_rm = 0U;
        std::uint64_t d_ex = 0U;
        std::uint8_t has_dp = 0U;
        geometry::Point3D dp{};
        std::uint8_t has_eta = 0U;
        double eta = 0.0;
        std::uint32_t hist_n = 0U;

        if (!get_pod(body, off, t.track_id) || !get_pod(body, off, r_u8) ||
            !get_pod(body, off, t.group_count) || !get_str(body, off, t.callsign_or_label) ||
            !get_pod(body, off, b) || !get_pod(body, off, f) || !get_pod(body, off, z) ||
            !get_pod(body, off, rm) || !get_pt(body, off, t.current_position) ||
            !get_pod(body, off, t.velocity.vx_m_per_s) ||
            !get_pod(body, off, t.velocity.vy_m_per_s) ||
            !get_pod(body, off, t.velocity.vz_m_per_s) || !get_pod(body, off, t.speed_m_per_s) ||
            !get_pod(body, off, t.heading_deg) || !get_pod(body, off, t.distance_traveled_m) ||
            !get_pod(body, off, mv_u8) || !get_pod(body, off, t.confidence) ||
            !get_ts(body, off, t.first_seen_at) || !get_ts(body, off, t.last_seen_at) ||
            !get_pod(body, off, sid) || !get_pod(body, off, st_b) || !get_pod(body, off, ev_b) ||
            !get_pod(body, off, ast_b) || !get_pod(body, off, sim_b) ||
            !get_pod(body, off, d_rm) || !get_pod(body, off, d_ex) ||
            !get_pod(body, off, has_dp) || !get_pt(body, off, dp) ||
            !get_str(body, off, t.destination_label) || !get_pod(body, off, has_eta) ||
            !get_pod(body, off, eta) || !get_pod(body, off, t.evacuation_priority_score) ||
            !get_pod(body, off, hist_n) || hist_n > 4096U) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Truncated tracked entity record");
        }
        t.role = static_cast<TrackedPersonRole>(r_u8);
        t.building_id = domain::ids::BuildingId(b);
        t.floor_id = domain::ids::FloorId(f);
        t.zone_id = domain::ids::ZoneId(z);
        t.room_id = domain::ids::RoomId(rm);
        t.movement_state = static_cast<MovementState>(mv_u8);
        t.last_source_sensor_id = domain::ids::SensorId(sid);
        t.stale = (st_b != 0U);
        t.evacuated = (ev_b != 0U);
        t.requires_assistance = (ast_b != 0U);
        t.simulated = (sim_b != 0U);
        t.destination_room_id = domain::ids::RoomId(d_rm);
        t.destination_exit_id = domain::ids::ExitId(d_ex);
        if (has_dp != 0U) {
            t.destination_position = dp;
        }
        if (has_eta != 0U) {
            t.estimated_eta_s = eta;
        }

        t.history.reserve(hist_n);
        for (std::uint32_t hi = 0U; hi < hist_n; ++hi) {
            TrackedTrajectorySample hs;
            std::uint64_t hf = 0U;
            std::uint64_t hz = 0U;
            std::uint64_t hrm = 0U;
            std::uint64_t hsid = 0U;
            std::uint8_t hm = 0U;
            if (!get_ts(body, off, hs.timestamp) || !get_pt(body, off, hs.position) ||
                !get_pod(body, off, hs.velocity.vx_m_per_s) ||
                !get_pod(body, off, hs.velocity.vy_m_per_s) ||
                !get_pod(body, off, hs.velocity.vz_m_per_s) ||
                !get_pod(body, off, hs.speed_m_per_s) || !get_pod(body, off, hf) ||
                !get_pod(body, off, hz) || !get_pod(body, off, hrm) ||
                !get_pod(body, off, hs.confidence) || !get_pod(body, off, hsid) ||
                !get_pod(body, off, hm)) {
                return core::Status::failure(core::ErrorCode::InvalidArgument,
                                             "Truncated history sample");
            }
            hs.floor_id = domain::ids::FloorId(hf);
            hs.zone_id = domain::ids::ZoneId(hz);
            hs.room_id = domain::ids::RoomId(hrm);
            hs.source_sensor_id = domain::ids::SensorId(hsid);
            hs.movement_state = static_cast<MovementState>(hm);
            t.history.push_back(std::move(hs));
        }

        std::uint32_t pred_n = 0U;
        if (!get_pod(body, off, pred_n) || pred_n > 64U) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Invalid predicted points count");
        }
        t.predicted_positions.reserve(pred_n);
        for (std::uint32_t pi = 0U; pi < pred_n; ++pi) {
            PredictedTrajectoryPoint pt;
            std::uint64_t pf = 0U;
            if (!get_pod(body, off, pt.horizon_s) || !get_pt(body, off, pt.predicted_position) ||
                !get_pod(body, off, pf) || !get_pod(body, off, pt.confidence) ||
                !get_pod(body, off, pt.uncertainty_radius_m)) {
                return core::Status::failure(core::ErrorCode::InvalidArgument,
                                             "Truncated predicted trajectory point");
            }
            pt.estimated_floor_id = domain::ids::FloorId(pf);
            t.predicted_positions.push_back(std::move(pt));
        }
        s.tracks.push_back(std::move(t));
    }

    std::uint32_t zn = 0U;
    if (!get_pod(body, off, zn) || zn > 16384U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid zone summary count");
    }
    s.zone_summaries.reserve(zn);
    for (std::uint32_t zi = 0U; zi < zn; ++zi) {
        ZoneOccupancySnapshot z;
        std::uint64_t b = 0U;
        std::uint64_t f = 0U;
        std::uint64_t z_id = 0U;
        std::uint64_t r_id = 0U;
        if (!get_pod(body, off, b) || !get_pod(body, off, f) || !get_pod(body, off, z_id) ||
            !get_pod(body, off, r_id) || !get_pod(body, off, z.total_people) ||
            !get_pod(body, off, z.firefighters) || !get_pod(body, off, z.visitors) ||
            !get_pod(body, off, z.disabled) || !get_pod(body, off, z.children) ||
            !get_pod(body, off, z.patients) || !get_pod(body, off, z.security) ||
            !get_pod(body, off, z.maintenance) || !get_pod(body, off, z.moving_count) ||
            !get_pod(body, off, z.stalled_or_trapped) ||
            !get_pod(body, off, z.max_evacuation_priority) ||
            !get_pod(body, off, z.average_confidence)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Truncated zone occupancy summary");
        }
        z.building_id = domain::ids::BuildingId(b);
        z.floor_id = domain::ids::FloorId(f);
        z.zone_id = domain::ids::ZoneId(z_id);
        z.room_id = domain::ids::RoomId(r_id);
        s.zone_summaries.push_back(std::move(z));
    }

    if (off != body.size()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Trailing bytes in occupancy snapshot");
    }
    return s;
}

std::string OccupancyBinaryCodec::to_json(const OccupancyIntelligenceSnapshot& s) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(3);
    oss << "{\"sequence\":" << s.snapshot_sequence
        << ",\"captured_at_ns\":" << s.captured_at.nanoseconds()
        << ",\"total_active_occupants\":" << s.total_active_occupants
        << ",\"total_firefighters\":" << s.total_firefighters
        << ",\"vulnerable_count\":" << s.vulnerable_count
        << ",\"stalled_or_trapped_count\":" << s.stalled_or_trapped_count
        << ",\"tracks\":[";
    for (std::size_t i = 0U; i < s.tracks.size(); ++i) {
        if (i > 0U) {
            oss << ",";
        }
        const auto& t = s.tracks[i];
        oss << "{\"track_id\":" << t.track_id
            << ",\"role\":\"" << to_string(t.role) << "\""
            << ",\"count\":" << t.group_count
            << ",\"pos\":[" << t.current_position.x << "," << t.current_position.y << ","
            << t.current_position.z << "]"
            << ",\"speed\":" << t.speed_m_per_s
            << ",\"movement\":\"" << to_string(t.movement_state) << "\""
            << ",\"confidence\":" << t.confidence
            << ",\"eta_s\":" << (t.estimated_eta_s.has_value() ? *t.estimated_eta_s : -1.0)
            << "}";
    }
    oss << "]}";
    return oss.str();
}

} // namespace firevision::sensors
