#include "firevision/sensors/firefighter_twin_types.hpp"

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

std::uint64_t fnv1a_ft(const std::uint8_t* data, std::size_t len) noexcept {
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

bool ScbaAirTankStatus::operator==(const ScbaAirTankStatus& other) const noexcept {
    return cylinder_volume_l == other.cylinder_volume_l &&
           max_pressure_bar == other.max_pressure_bar && pressure_bar == other.pressure_bar &&
           remaining_percent == other.remaining_percent &&
           consumption_l_per_min == other.consumption_l_per_min &&
           estimated_minutes_remaining == other.estimated_minutes_remaining &&
           low_air_alarm == other.low_air_alarm &&
           vibralert_critical == other.vibralert_critical;
}

bool EquipmentGearItem::operator==(const EquipmentGearItem& other) const noexcept {
    return item_name == other.item_name && operational == other.operational &&
           battery_or_integrity_percent == other.battery_or_integrity_percent;
}

FirefighterEquipmentLoadout::FirefighterEquipmentLoadout(
    const FirefighterEquipmentLoadout& other)
    : scba_unit_ok(other.scba_unit_ok),
      pass_device_armed(other.pass_device_armed),
      pass_alarm_active(other.pass_alarm_active),
      thermal_imager_ok(other.thermal_imager_ok),
      radio_transceiver_ok(other.radio_transceiver_ok),
      hose_line_charged(other.hose_line_charged),
      forcible_entry_tool(other.forcible_entry_tool),
      ppe_integrity_percent(other.ppe_integrity_percent) {
    copy_vector_bounded(extra_gear, other.extra_gear);
}

FirefighterEquipmentLoadout& FirefighterEquipmentLoadout::operator=(
    const FirefighterEquipmentLoadout& other) {
    if (this == &other) {
        return *this;
    }
    FirefighterEquipmentLoadout copy(other);
    *this = std::move(copy);
    return *this;
}

bool FirefighterEquipmentLoadout::operator==(
    const FirefighterEquipmentLoadout& other) const noexcept {
    return scba_unit_ok == other.scba_unit_ok && pass_device_armed == other.pass_device_armed &&
           pass_alarm_active == other.pass_alarm_active &&
           thermal_imager_ok == other.thermal_imager_ok &&
           radio_transceiver_ok == other.radio_transceiver_ok &&
           hose_line_charged == other.hose_line_charged &&
           forcible_entry_tool == other.forcible_entry_tool &&
           ppe_integrity_percent == other.ppe_integrity_percent && extra_gear == other.extra_gear;
}

bool FirefighterThermalState::operator==(const FirefighterThermalState& other) const noexcept {
    return ambient_temperature_k == other.ambient_temperature_k &&
           suit_outer_temp_k == other.suit_outer_temp_k &&
           core_body_temp_c == other.core_body_temp_c &&
           heat_flux_kw_m2 == other.heat_flux_kw_m2 &&
           cumulative_heat_dose_kj_m2 == other.cumulative_heat_dose_kj_m2 &&
           safe_work_minutes_remaining == other.safe_work_minutes_remaining &&
           exposure_zone == other.exposure_zone;
}

bool FirefighterMissionAssignment::operator==(
    const FirefighterMissionAssignment& other) const noexcept {
    return mission_id == other.mission_id && mission_type == other.mission_type &&
           assigned_by == other.assigned_by && target_floor_id == other.target_floor_id &&
           target_zone_id == other.target_zone_id && target_room_id == other.target_room_id &&
           status == other.status && assigned_at == other.assigned_at &&
           objective_summary == other.objective_summary;
}

bool FirefighterCommsState::operator==(const FirefighterCommsState& other) const noexcept {
    return radio_connected == other.radio_connected &&
           signal_strength_dbm == other.signal_strength_dbm &&
           packet_loss_rate == other.packet_loss_rate &&
           last_heartbeat_at == other.last_heartbeat_at &&
           last_ack_at == other.last_ack_at && mayday_active == other.mayday_active &&
           telemetry_age_ms == other.telemetry_age_ms && comms_status == other.comms_status;
}

FirefighterDigitalTwinState::FirefighterDigitalTwinState(
    const FirefighterDigitalTwinState& other)
    : firefighter_id(other.firefighter_id),
      callsign(other.callsign),
      squad_id(other.squad_id),
      building_id(other.building_id),
      floor_id(other.floor_id),
      zone_id(other.zone_id),
      room_id(other.room_id),
      position(other.position),
      heart_rate_bpm(other.heart_rate_bpm),
      peak_heart_rate_bpm(other.peak_heart_rate_bpm),
      respiratory_rate_rpm(other.respiratory_rate_rpm),
      health(other.health),
      biometric_fatigue_score(other.biometric_fatigue_score),
      air_tank(other.air_tank),
      equipment(other.equipment),
      thermal(other.thermal),
      mission(other.mission),
      velocity(other.velocity),
      speed_m_per_s(other.speed_m_per_s),
      heading_deg(other.heading_deg),
      distance_traveled_m(other.distance_traveled_m),
      movement_state(other.movement_state),
      stationary_duration_s(other.stationary_duration_s),
      comms(other.comms),
      predicted_exit_eta_s(other.predicted_exit_eta_s),
      recall_recommended(other.recall_recommended),
      needs_rescue_rit(other.needs_rescue_rit),
      safety_score(other.safety_score),
      first_seen_at(other.first_seen_at),
      last_seen_at(other.last_seen_at),
      simulated(other.simulated) {
    copy_vector_bounded(breadcrumb_history, other.breadcrumb_history);
    copy_vector_bounded(alerts, other.alerts);
}

FirefighterDigitalTwinState& FirefighterDigitalTwinState::operator=(
    const FirefighterDigitalTwinState& other) {
    if (this == &other) {
        return *this;
    }
    FirefighterDigitalTwinState copy(other);
    *this = std::move(copy);
    return *this;
}

bool FirefighterDigitalTwinState::operator==(
    const FirefighterDigitalTwinState& other) const noexcept {
    return firefighter_id == other.firefighter_id && callsign == other.callsign &&
           squad_id == other.squad_id && building_id == other.building_id &&
           floor_id == other.floor_id && zone_id == other.zone_id &&
           room_id == other.room_id && position == other.position &&
           heart_rate_bpm == other.heart_rate_bpm &&
           peak_heart_rate_bpm == other.peak_heart_rate_bpm &&
           respiratory_rate_rpm == other.respiratory_rate_rpm && health == other.health &&
           biometric_fatigue_score == other.biometric_fatigue_score &&
           air_tank == other.air_tank && equipment == other.equipment &&
           thermal == other.thermal && mission == other.mission &&
           velocity == other.velocity && speed_m_per_s == other.speed_m_per_s &&
           heading_deg == other.heading_deg && distance_traveled_m == other.distance_traveled_m &&
           movement_state == other.movement_state &&
           stationary_duration_s == other.stationary_duration_s && comms == other.comms &&
           breadcrumb_history == other.breadcrumb_history &&
           predicted_exit_eta_s == other.predicted_exit_eta_s &&
           recall_recommended == other.recall_recommended &&
           needs_rescue_rit == other.needs_rescue_rit && safety_score == other.safety_score &&
           first_seen_at == other.first_seen_at && last_seen_at == other.last_seen_at &&
           simulated == other.simulated && alerts == other.alerts;
}

SquadDigitalTwinSnapshot::SquadDigitalTwinSnapshot(const SquadDigitalTwinSnapshot& other)
    : building_id(other.building_id),
      captured_at(other.captured_at),
      snapshot_sequence(other.snapshot_sequence),
      total_firefighters(other.total_firefighters),
      interior_active_count(other.interior_active_count),
      recall_recommended_count(other.recall_recommended_count),
      mayday_or_rit_count(other.mayday_or_rit_count),
      min_air_minutes_remaining(other.min_air_minutes_remaining),
      min_safety_score(other.min_safety_score),
      summary(other.summary) {
    copy_vector_bounded(firefighters, other.firefighters);
}

SquadDigitalTwinSnapshot& SquadDigitalTwinSnapshot::operator=(
    const SquadDigitalTwinSnapshot& other) {
    if (this == &other) {
        return *this;
    }
    SquadDigitalTwinSnapshot copy(other);
    *this = std::move(copy);
    return *this;
}

const FirefighterDigitalTwinState* SquadDigitalTwinSnapshot::find_firefighter(
    domain::ids::FirefighterId id) const noexcept {
    for (const auto& f : firefighters) {
        if (f.firefighter_id == id) {
            return &f;
        }
    }
    return nullptr;
}

bool SquadDigitalTwinSnapshot::operator==(const SquadDigitalTwinSnapshot& other) const noexcept {
    return building_id == other.building_id && captured_at == other.captured_at &&
           snapshot_sequence == other.snapshot_sequence &&
           total_firefighters == other.total_firefighters &&
           interior_active_count == other.interior_active_count &&
           recall_recommended_count == other.recall_recommended_count &&
           mayday_or_rit_count == other.mayday_or_rit_count &&
           min_air_minutes_remaining == other.min_air_minutes_remaining &&
           min_safety_score == other.min_safety_score && firefighters == other.firefighters &&
           summary == other.summary;
}

std::vector<std::uint8_t> FirefighterTwinBinaryCodec::serialize_snapshot(
    const SquadDigitalTwinSnapshot& s) {
    std::vector<std::uint8_t> out;
    out.reserve(512U);
    put_pod(out, kFirefighterTwinMagic);
    put_pod(out, kFirefighterTwinVersion.major);
    put_pod(out, kFirefighterTwinVersion.minor);
    put_pod(out, kFirefighterTwinVersion.patch);

    put_pod(out, s.building_id.value());
    put_ts(out, s.captured_at);
    put_pod(out, s.snapshot_sequence);
    put_pod(out, static_cast<std::uint32_t>(s.total_firefighters));
    put_pod(out, static_cast<std::uint32_t>(s.interior_active_count));
    put_pod(out, static_cast<std::uint32_t>(s.recall_recommended_count));
    put_pod(out, static_cast<std::uint32_t>(s.mayday_or_rit_count));
    put_pod(out, s.min_air_minutes_remaining);
    put_pod(out, s.min_safety_score);
    put_str(out, s.summary);

    put_pod(out, static_cast<std::uint32_t>(s.firefighters.size()));
    for (const auto& f : s.firefighters) {
        put_pod(out, f.firefighter_id.value());
        put_str(out, f.callsign);
        put_str(out, f.squad_id);
        put_pod(out, f.building_id.value());
        put_pod(out, f.floor_id.value());
        put_pod(out, f.zone_id.value());
        put_pod(out, f.room_id.value());
        put_pt(out, f.position);

        put_pod(out, f.heart_rate_bpm);
        put_pod(out, f.peak_heart_rate_bpm);
        put_pod(out, f.respiratory_rate_rpm);
        put_pod(out, static_cast<std::uint8_t>(f.health));
        put_pod(out, f.biometric_fatigue_score);

        put_pod(out, f.air_tank.cylinder_volume_l);
        put_pod(out, f.air_tank.max_pressure_bar);
        put_pod(out, f.air_tank.pressure_bar);
        put_pod(out, f.air_tank.remaining_percent);
        put_pod(out, f.air_tank.consumption_l_per_min);
        put_pod(out, f.air_tank.estimated_minutes_remaining);
        put_pod(out, static_cast<std::uint8_t>(f.air_tank.low_air_alarm ? 1U : 0U));
        put_pod(out, static_cast<std::uint8_t>(f.air_tank.vibralert_critical ? 1U : 0U));

        put_pod(out, static_cast<std::uint8_t>(f.equipment.scba_unit_ok ? 1U : 0U));
        put_pod(out, static_cast<std::uint8_t>(f.equipment.pass_device_armed ? 1U : 0U));
        put_pod(out, static_cast<std::uint8_t>(f.equipment.pass_alarm_active ? 1U : 0U));
        put_pod(out, static_cast<std::uint8_t>(f.equipment.thermal_imager_ok ? 1U : 0U));
        put_pod(out, static_cast<std::uint8_t>(f.equipment.radio_transceiver_ok ? 1U : 0U));
        put_pod(out, static_cast<std::uint8_t>(f.equipment.hose_line_charged ? 1U : 0U));
        put_pod(out, static_cast<std::uint8_t>(f.equipment.forcible_entry_tool ? 1U : 0U));
        put_pod(out, f.equipment.ppe_integrity_percent);
        put_pod(out, static_cast<std::uint32_t>(f.equipment.extra_gear.size()));
        for (const auto& g : f.equipment.extra_gear) {
            put_str(out, g.item_name);
            put_pod(out, static_cast<std::uint8_t>(g.operational ? 1U : 0U));
            put_pod(out, g.battery_or_integrity_percent);
        }

        put_pod(out, f.thermal.ambient_temperature_k);
        put_pod(out, f.thermal.suit_outer_temp_k);
        put_pod(out, f.thermal.core_body_temp_c);
        put_pod(out, f.thermal.heat_flux_kw_m2);
        put_pod(out, f.thermal.cumulative_heat_dose_kj_m2);
        put_pod(out, f.thermal.safe_work_minutes_remaining);
        put_pod(out, static_cast<std::uint8_t>(f.thermal.exposure_zone));

        put_pod(out, f.mission.mission_id);
        put_str(out, f.mission.mission_type);
        put_str(out, f.mission.assigned_by);
        put_pod(out, f.mission.target_floor_id.value());
        put_pod(out, f.mission.target_zone_id.value());
        put_pod(out, f.mission.target_room_id.value());
        put_pod(out, static_cast<std::uint8_t>(f.mission.status));
        put_ts(out, f.mission.assigned_at);
        put_str(out, f.mission.objective_summary);

        put_pod(out, f.velocity.vx_m_per_s);
        put_pod(out, f.velocity.vy_m_per_s);
        put_pod(out, f.velocity.vz_m_per_s);
        put_pod(out, f.speed_m_per_s);
        put_pod(out, f.heading_deg);
        put_pod(out, f.distance_traveled_m);
        put_pod(out, static_cast<std::uint8_t>(f.movement_state));
        put_pod(out, f.stationary_duration_s);

        put_pod(out, static_cast<std::uint8_t>(f.comms.radio_connected ? 1U : 0U));
        put_pod(out, f.comms.signal_strength_dbm);
        put_pod(out, f.comms.packet_loss_rate);
        put_ts(out, f.comms.last_heartbeat_at);
        put_ts(out, f.comms.last_ack_at);
        put_pod(out, static_cast<std::uint8_t>(f.comms.mayday_active ? 1U : 0U));
        put_pod(out, f.comms.telemetry_age_ms);
        put_pod(out, static_cast<std::uint8_t>(f.comms.comms_status));

        put_pod(out, static_cast<std::uint32_t>(f.breadcrumb_history.size()));
        for (const auto& bc : f.breadcrumb_history) {
            put_ts(out, bc.timestamp);
            put_pt(out, bc.position);
            put_pod(out, bc.velocity.vx_m_per_s);
            put_pod(out, bc.velocity.vy_m_per_s);
            put_pod(out, bc.velocity.vz_m_per_s);
            put_pod(out, bc.speed_m_per_s);
            put_pod(out, bc.floor_id.value());
            put_pod(out, bc.zone_id.value());
            put_pod(out, bc.room_id.value());
            put_pod(out, bc.confidence);
            put_pod(out, bc.source_sensor_id.value());
            put_pod(out, static_cast<std::uint8_t>(bc.movement_state));
        }

        put_pod(out, static_cast<std::uint8_t>(f.predicted_exit_eta_s.has_value() ? 1U : 0U));
        put_pod(out, f.predicted_exit_eta_s.has_value() ? *f.predicted_exit_eta_s : 0.0);
        put_pod(out, static_cast<std::uint8_t>(f.recall_recommended ? 1U : 0U));
        put_pod(out, static_cast<std::uint8_t>(f.needs_rescue_rit ? 1U : 0U));
        put_pod(out, f.safety_score);
        put_ts(out, f.first_seen_at);
        put_ts(out, f.last_seen_at);
        put_pod(out, static_cast<std::uint8_t>(f.simulated ? 1U : 0U));

        put_pod(out, static_cast<std::uint32_t>(f.alerts.size()));
        for (const auto& al : f.alerts) {
            put_str(out, al);
        }
    }

    const std::uint64_t csum = fnv1a_ft(out.data(), out.size());
    put_pod(out, csum);
    return out;
}

core::Result<SquadDigitalTwinSnapshot> FirefighterTwinBinaryCodec::deserialize_snapshot(
    const std::vector<std::uint8_t>& bytes) {
    if (bytes.size() < sizeof(std::uint32_t) + sizeof(std::uint64_t)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Firefighter twin frame truncated");
    }
    const std::size_t payload_end = bytes.size() - sizeof(std::uint64_t);
    std::uint64_t stored = 0U;
    std::memcpy(&stored, bytes.data() + payload_end, sizeof(std::uint64_t));
    if (fnv1a_ft(bytes.data(), payload_end) != stored) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Firefighter twin checksum mismatch");
    }

    const std::vector<std::uint8_t> body(
        bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(payload_end));
    std::size_t off = 0U;
    std::uint32_t magic = 0U;
    std::uint16_t maj = 0U;
    std::uint16_t min = 0U;
    std::uint16_t pat = 0U;
    if (!get_pod(body, off, magic) || magic != kFirefighterTwinMagic ||
        !get_pod(body, off, maj) || !get_pod(body, off, min) || !get_pod(body, off, pat) ||
        maj != kFirefighterTwinVersion.major) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid firefighter twin magic/version");
    }

    SquadDigitalTwinSnapshot s;
    std::uint64_t b = 0U;
    std::uint32_t tot = 0U;
    std::uint32_t int_c = 0U;
    std::uint32_t rec_c = 0U;
    std::uint32_t may_c = 0U;
    std::uint32_t ff_n = 0U;
    if (!get_pod(body, off, b) || !get_ts(body, off, s.captured_at) ||
        !get_pod(body, off, s.snapshot_sequence) || !get_pod(body, off, tot) ||
        !get_pod(body, off, int_c) || !get_pod(body, off, rec_c) ||
        !get_pod(body, off, may_c) || !get_pod(body, off, s.min_air_minutes_remaining) ||
        !get_pod(body, off, s.min_safety_score) || !get_str(body, off, s.summary) ||
        !get_pod(body, off, ff_n) || ff_n > 2048U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Truncated firefighter squad header");
    }
    s.building_id = domain::ids::BuildingId(b);
    s.total_firefighters = tot;
    s.interior_active_count = int_c;
    s.recall_recommended_count = rec_c;
    s.mayday_or_rit_count = may_c;

    s.firefighters.reserve(ff_n);
    for (std::uint32_t i = 0U; i < ff_n; ++i) {
        FirefighterDigitalTwinState f;
        std::uint64_t fid = 0U;
        std::uint64_t fb = 0U;
        std::uint64_t ff = 0U;
        std::uint64_t fz = 0U;
        std::uint64_t fr = 0U;
        std::uint8_t h_u8 = 0U;
        std::uint8_t la = 0U;
        std::uint8_t vc = 0U;
        std::uint8_t eq[7]{};
        std::uint32_t eg_n = 0U;
        if (!get_pod(body, off, fid) || !get_str(body, off, f.callsign) ||
            !get_str(body, off, f.squad_id) || !get_pod(body, off, fb) ||
            !get_pod(body, off, ff) || !get_pod(body, off, fz) || !get_pod(body, off, fr) ||
            !get_pt(body, off, f.position) || !get_pod(body, off, f.heart_rate_bpm) ||
            !get_pod(body, off, f.peak_heart_rate_bpm) ||
            !get_pod(body, off, f.respiratory_rate_rpm) || !get_pod(body, off, h_u8) ||
            !get_pod(body, off, f.biometric_fatigue_score) ||
            !get_pod(body, off, f.air_tank.cylinder_volume_l) ||
            !get_pod(body, off, f.air_tank.max_pressure_bar) ||
            !get_pod(body, off, f.air_tank.pressure_bar) ||
            !get_pod(body, off, f.air_tank.remaining_percent) ||
            !get_pod(body, off, f.air_tank.consumption_l_per_min) ||
            !get_pod(body, off, f.air_tank.estimated_minutes_remaining) ||
            !get_pod(body, off, la) || !get_pod(body, off, vc) ||
            !get_pod(body, off, eq[0]) || !get_pod(body, off, eq[1]) ||
            !get_pod(body, off, eq[2]) || !get_pod(body, off, eq[3]) ||
            !get_pod(body, off, eq[4]) || !get_pod(body, off, eq[5]) ||
            !get_pod(body, off, eq[6]) || !get_pod(body, off, f.equipment.ppe_integrity_percent) ||
            !get_pod(body, off, eg_n) || eg_n > 64U) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Truncated firefighter twin header");
        }
        f.firefighter_id = domain::ids::FirefighterId(fid);
        f.building_id = domain::ids::BuildingId(fb);
        f.floor_id = domain::ids::FloorId(ff);
        f.zone_id = domain::ids::ZoneId(fz);
        f.room_id = domain::ids::RoomId(fr);
        f.health = static_cast<FirefighterBiometricHealth>(h_u8);
        f.air_tank.low_air_alarm = (la != 0U);
        f.air_tank.vibralert_critical = (vc != 0U);
        f.equipment.scba_unit_ok = (eq[0] != 0U);
        f.equipment.pass_device_armed = (eq[1] != 0U);
        f.equipment.pass_alarm_active = (eq[2] != 0U);
        f.equipment.thermal_imager_ok = (eq[3] != 0U);
        f.equipment.radio_transceiver_ok = (eq[4] != 0U);
        f.equipment.hose_line_charged = (eq[5] != 0U);
        f.equipment.forcible_entry_tool = (eq[6] != 0U);

        f.equipment.extra_gear.reserve(eg_n);
        for (std::uint32_t gi = 0U; gi < eg_n; ++gi) {
            EquipmentGearItem g;
            std::uint8_t op = 0U;
            if (!get_str(body, off, g.item_name) || !get_pod(body, off, op) ||
                !get_pod(body, off, g.battery_or_integrity_percent)) {
                return core::Status::failure(core::ErrorCode::InvalidArgument,
                                             "Truncated gear item");
            }
            g.operational = (op != 0U);
            f.equipment.extra_gear.push_back(std::move(g));
        }

        std::uint8_t ez = 0U;
        std::uint64_t mf = 0U;
        std::uint64_t mz = 0U;
        std::uint64_t mr = 0U;
        std::uint8_t ms = 0U;
        std::uint8_t mvs = 0U;
        std::uint8_t rc = 0U;
        std::uint8_t may = 0U;
        std::uint8_t cs = 0U;
        std::uint32_t bc_n = 0U;
        if (!get_pod(body, off, f.thermal.ambient_temperature_k) ||
            !get_pod(body, off, f.thermal.suit_outer_temp_k) ||
            !get_pod(body, off, f.thermal.core_body_temp_c) ||
            !get_pod(body, off, f.thermal.heat_flux_kw_m2) ||
            !get_pod(body, off, f.thermal.cumulative_heat_dose_kj_m2) ||
            !get_pod(body, off, f.thermal.safe_work_minutes_remaining) || !get_pod(body, off, ez) ||
            !get_pod(body, off, f.mission.mission_id) || !get_str(body, off, f.mission.mission_type) ||
            !get_str(body, off, f.mission.assigned_by) || !get_pod(body, off, mf) ||
            !get_pod(body, off, mz) || !get_pod(body, off, mr) || !get_pod(body, off, ms) ||
            !get_ts(body, off, f.mission.assigned_at) ||
            !get_str(body, off, f.mission.objective_summary) ||
            !get_pod(body, off, f.velocity.vx_m_per_s) ||
            !get_pod(body, off, f.velocity.vy_m_per_s) ||
            !get_pod(body, off, f.velocity.vz_m_per_s) || !get_pod(body, off, f.speed_m_per_s) ||
            !get_pod(body, off, f.heading_deg) || !get_pod(body, off, f.distance_traveled_m) ||
            !get_pod(body, off, mvs) || !get_pod(body, off, f.stationary_duration_s) ||
            !get_pod(body, off, rc) || !get_pod(body, off, f.comms.signal_strength_dbm) ||
            !get_pod(body, off, f.comms.packet_loss_rate) ||
            !get_ts(body, off, f.comms.last_heartbeat_at) ||
            !get_ts(body, off, f.comms.last_ack_at) || !get_pod(body, off, may) ||
            !get_pod(body, off, f.comms.telemetry_age_ms) || !get_pod(body, off, cs) ||
            !get_pod(body, off, bc_n) || bc_n > 1024U) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Truncated firefighter telemetry section");
        }
        f.thermal.exposure_zone = static_cast<ThermalExposureZone>(ez);
        f.mission.target_floor_id = domain::ids::FloorId(mf);
        f.mission.target_zone_id = domain::ids::ZoneId(mz);
        f.mission.target_room_id = domain::ids::RoomId(mr);
        f.mission.status = static_cast<FirefighterMissionStatus>(ms);
        f.movement_state = static_cast<MovementState>(mvs);
        f.comms.radio_connected = (rc != 0U);
        f.comms.mayday_active = (may != 0U);
        f.comms.comms_status = static_cast<FirefighterCommsStatus>(cs);

        f.breadcrumb_history.reserve(bc_n);
        for (std::uint32_t bi = 0U; bi < bc_n; ++bi) {
            TrackedTrajectorySample bc;
            std::uint64_t bcf = 0U;
            std::uint64_t bcz = 0U;
            std::uint64_t bcr = 0U;
            std::uint64_t bcs = 0U;
            std::uint8_t bcm = 0U;
            if (!get_ts(body, off, bc.timestamp) || !get_pt(body, off, bc.position) ||
                !get_pod(body, off, bc.velocity.vx_m_per_s) ||
                !get_pod(body, off, bc.velocity.vy_m_per_s) ||
                !get_pod(body, off, bc.velocity.vz_m_per_s) ||
                !get_pod(body, off, bc.speed_m_per_s) || !get_pod(body, off, bcf) ||
                !get_pod(body, off, bcz) || !get_pod(body, off, bcr) ||
                !get_pod(body, off, bc.confidence) || !get_pod(body, off, bcs) ||
                !get_pod(body, off, bcm)) {
                return core::Status::failure(core::ErrorCode::InvalidArgument,
                                             "Truncated firefighter breadcrumb");
            }
            bc.floor_id = domain::ids::FloorId(bcf);
            bc.zone_id = domain::ids::ZoneId(bcz);
            bc.room_id = domain::ids::RoomId(bcr);
            bc.source_sensor_id = domain::ids::SensorId(bcs);
            bc.movement_state = static_cast<MovementState>(bcm);
            f.breadcrumb_history.push_back(std::move(bc));
        }

        std::uint8_t has_eta = 0U;
        double eta_val = 0.0;
        std::uint8_t rec_b = 0U;
        std::uint8_t rit_b = 0U;
        std::uint8_t sim_b = 0U;
        std::uint32_t al_n = 0U;
        if (!get_pod(body, off, has_eta) || !get_pod(body, off, eta_val) ||
            !get_pod(body, off, rec_b) || !get_pod(body, off, rit_b) ||
            !get_pod(body, off, f.safety_score) || !get_ts(body, off, f.first_seen_at) ||
            !get_ts(body, off, f.last_seen_at) || !get_pod(body, off, sim_b) ||
            !get_pod(body, off, al_n) || al_n > 64U) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Truncated firefighter footer");
        }
        if (has_eta != 0U) {
            f.predicted_exit_eta_s = eta_val;
        }
        f.recall_recommended = (rec_b != 0U);
        f.needs_rescue_rit = (rit_b != 0U);
        f.simulated = (sim_b != 0U);
        f.alerts.reserve(al_n);
        for (std::uint32_t ai = 0U; ai < al_n; ++ai) {
            std::string al;
            if (!get_str(body, off, al)) {
                return core::Status::failure(core::ErrorCode::InvalidArgument,
                                             "Truncated firefighter alert");
            }
            f.alerts.push_back(std::move(al));
        }
        s.firefighters.push_back(std::move(f));
    }

    if (off != body.size()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Trailing bytes in firefighter twin snapshot");
    }
    return s;
}

std::string FirefighterTwinBinaryCodec::to_json(const SquadDigitalTwinSnapshot& s) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << "{\"building_id\":" << s.building_id.value()
        << ",\"sequence\":" << s.snapshot_sequence
        << ",\"total_firefighters\":" << s.total_firefighters
        << ",\"recall_recommended\":" << s.recall_recommended_count
        << ",\"mayday_or_rit\":" << s.mayday_or_rit_count
        << ",\"min_air_min\":" << s.min_air_minutes_remaining
        << ",\"firefighters\":[";
    for (std::size_t i = 0U; i < s.firefighters.size(); ++i) {
        if (i > 0U) {
            oss << ",";
        }
        const auto& f = s.firefighters[i];
        oss << "{\"id\":" << f.firefighter_id.value()
            << ",\"callsign\":\"" << f.callsign << "\""
            << ",\"hr_bpm\":" << f.heart_rate_bpm
            << ",\"air_pct\":" << f.air_tank.remaining_percent
            << ",\"air_min\":" << f.air_tank.estimated_minutes_remaining
            << ",\"health\":\"" << to_string(f.health) << "\""
            << ",\"mission\":\"" << to_string(f.mission.status) << "\""
            << ",\"comms\":\"" << to_string(f.comms.comms_status) << "\""
            << ",\"safety\":" << f.safety_score
            << "}";
    }
    oss << "]}";
    return oss.str();
}

} // namespace firevision::sensors
