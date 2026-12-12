#include "firevision/simulation/events/event_injection_engine.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <set>
#include <sstream>
#include <utility>

namespace firevision::simulation {

namespace {

constexpr std::uint32_t kMaxEncodedCount = 1000000U;

void push_unique_u64(std::vector<std::uint64_t>& vec, std::uint64_t id) {
    if (id != 0U && std::find(vec.begin(), vec.end(), id) == vec.end()) {
        vec.push_back(id);
    }
}

std::uint64_t fnv1a_bytes(const std::uint8_t* data, std::size_t len) noexcept {
    std::uint64_t h = 14695981039346656037ULL;
    for (std::size_t i = 0U; i < len; ++i) {
        h ^= static_cast<std::uint64_t>(data[i]);
        h *= 1099511628211ULL;
    }
    return h;
}

void w_u8(std::vector<std::uint8_t>& o, std::uint8_t v) { o.push_back(v); }
void w_bool(std::vector<std::uint8_t>& o, bool v) { o.push_back(v ? 1U : 0U); }

void w_u16(std::vector<std::uint8_t>& o, std::uint16_t v) {
    o.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    o.push_back(static_cast<std::uint8_t>(v & 0xFFU));
}

void w_u32(std::vector<std::uint8_t>& o, std::uint32_t v) {
    for (int s = 24; s >= 0; s -= 8) {
        o.push_back(static_cast<std::uint8_t>((v >> static_cast<unsigned>(s)) & 0xFFU));
    }
}

void w_u64(std::vector<std::uint8_t>& o, std::uint64_t v) {
    for (int s = 56; s >= 0; s -= 8) {
        o.push_back(static_cast<std::uint8_t>((v >> static_cast<unsigned>(s)) & 0xFFU));
    }
}

void w_f64(std::vector<std::uint8_t>& o, double v) {
    std::uint64_t bits = 0U;
    std::memcpy(&bits, &v, sizeof(bits));
    w_u64(o, bits);
}

void w_str(std::vector<std::uint8_t>& o, const std::string& s) {
    w_u32(o, static_cast<std::uint32_t>(s.size()));
    o.insert(o.end(), s.begin(), s.end());
}

struct BinReader {
    const std::vector<std::uint8_t>& buf;
    std::size_t off{0U};

    [[nodiscard]] bool has(std::size_t n) const noexcept { return off + n <= buf.size(); }

    [[nodiscard]] bool r_u8(std::uint8_t& out) noexcept {
        if (!has(1U)) return false;
        out = buf[off++];
        return true;
    }

    [[nodiscard]] bool r_bool(bool& out) noexcept {
        std::uint8_t v = 0U;
        if (!r_u8(v)) return false;
        out = (v != 0U);
        return true;
    }

    [[nodiscard]] bool r_u16(std::uint16_t& out) noexcept {
        if (!has(2U)) return false;
        out = static_cast<std::uint16_t>((static_cast<std::uint16_t>(buf[off]) << 8U) |
                                         static_cast<std::uint16_t>(buf[off + 1U]));
        off += 2U;
        return true;
    }

    [[nodiscard]] bool r_u32(std::uint32_t& out) noexcept {
        if (!has(4U)) return false;
        out = 0U;
        for (std::size_t i = 0U; i < 4U; ++i) {
            out = (out << 8U) | static_cast<std::uint32_t>(buf[off + i]);
        }
        off += 4U;
        return true;
    }

    [[nodiscard]] bool r_u64(std::uint64_t& out) noexcept {
        if (!has(8U)) return false;
        out = 0ULL;
        for (std::size_t i = 0U; i < 8U; ++i) {
            out = (out << 8ULL) | static_cast<std::uint64_t>(buf[off + i]);
        }
        off += 8U;
        return true;
    }

    [[nodiscard]] bool r_f64(double& out) noexcept {
        std::uint64_t bits = 0ULL;
        if (!r_u64(bits)) return false;
        std::memcpy(&out, &bits, sizeof(out));
        return true;
    }

    [[nodiscard]] bool r_str(std::string& out) {
        std::uint32_t len = 0U;
        if (!r_u32(len) || len > kMaxEncodedCount || !has(len)) return false;
        out.assign(reinterpret_cast<const char*>(buf.data() + off), len);
        off += len;
        return true;
    }
};

void write_snapshot(std::vector<std::uint8_t>& o, const SimulationWorldEffectsSnapshot& s) {
    w_str(o, s.environment_tag);
    w_u32(o, static_cast<std::uint32_t>(s.room_effects.size()));
    for (const auto& kv : s.room_effects) {
        w_u64(o, kv.first);
        w_u64(o, kv.second.room_id);
        w_bool(o, kv.second.has_active_fire);
        w_f64(o, kv.second.fire_intensity_kw);
        w_f64(o, kv.second.smoke_density_ratio);
        w_f64(o, kv.second.water_depth_m);
        w_f64(o, kv.second.gas_ppm);
        w_f64(o, kv.second.explosion_damage_ratio);
        w_bool(o, kv.second.flashover_occurred);
        w_bool(o, kv.second.power_lost);
    }
    w_u32(o, static_cast<std::uint32_t>(s.door_open_states.size()));
    for (const auto& kv : s.door_open_states) {
        w_u64(o, kv.first);
        w_bool(o, kv.second);
    }
    w_bool(o, s.global_power_failed);

    auto write_u64_vec = [&](const std::vector<std::uint64_t>& vec) {
        w_u32(o, static_cast<std::uint32_t>(vec.size()));
        for (const auto v : vec) {
            w_u64(o, v);
        }
    };
    write_u64_vec(s.power_failed_floors);
    write_u64_vec(s.failed_sensor_ids);
    write_u64_vec(s.failed_camera_ids);
    write_u64_vec(s.comm_loss_zones);
    write_u64_vec(s.collapsed_occupant_ids);
    write_u64_vec(s.mayday_firefighter_ids);
    write_u64_vec(s.pass_alarm_firefighter_ids);

    w_u32(o, static_cast<std::uint32_t>(s.manual_overrides.size()));
    for (const auto& ov : s.manual_overrides) {
        w_u64(o, ov.source_event_id);
        w_f64(o, ov.applied_time_s);
        w_str(o, ov.key);
        w_str(o, ov.value);
    }
}

[[nodiscard]] bool read_snapshot(BinReader& r, SimulationWorldEffectsSnapshot& s) {
    if (!r.r_str(s.environment_tag)) return false;
    std::uint32_t room_n = 0U;
    if (!r.r_u32(room_n) || room_n > kMaxEncodedCount) return false;
    s.room_effects.clear();
    for (std::uint32_t i = 0U; i < room_n; ++i) {
        std::uint64_t key = 0U;
        RoomEventEffectState st{};
        if (!r.r_u64(key) || !r.r_u64(st.room_id) || !r.r_bool(st.has_active_fire) ||
            !r.r_f64(st.fire_intensity_kw) || !r.r_f64(st.smoke_density_ratio) ||
            !r.r_f64(st.water_depth_m) || !r.r_f64(st.gas_ppm) ||
            !r.r_f64(st.explosion_damage_ratio) || !r.r_bool(st.flashover_occurred) ||
            !r.r_bool(st.power_lost)) {
            return false;
        }
        s.room_effects[key] = st;
    }

    std::uint32_t door_n = 0U;
    if (!r.r_u32(door_n) || door_n > kMaxEncodedCount) return false;
    s.door_open_states.clear();
    for (std::uint32_t i = 0U; i < door_n; ++i) {
        std::uint64_t did = 0U;
        bool open = false;
        if (!r.r_u64(did) || !r.r_bool(open)) return false;
        s.door_open_states[did] = open;
    }
    if (!r.r_bool(s.global_power_failed)) return false;

    auto read_u64_vec = [&](std::vector<std::uint64_t>& vec) -> bool {
        std::uint32_t n = 0U;
        if (!r.r_u32(n) || n > kMaxEncodedCount) return false;
        vec.clear();
        vec.reserve(n);
        for (std::uint32_t i = 0U; i < n; ++i) {
            std::uint64_t v = 0U;
            if (!r.r_u64(v)) return false;
            vec.push_back(v);
        }
        return true;
    };
    if (!read_u64_vec(s.power_failed_floors) || !read_u64_vec(s.failed_sensor_ids) ||
        !read_u64_vec(s.failed_camera_ids) || !read_u64_vec(s.comm_loss_zones) ||
        !read_u64_vec(s.collapsed_occupant_ids) || !read_u64_vec(s.mayday_firefighter_ids) ||
        !read_u64_vec(s.pass_alarm_firefighter_ids)) {
        return false;
    }

    std::uint32_t ov_n = 0U;
    if (!r.r_u32(ov_n) || ov_n > kMaxEncodedCount) return false;
    s.manual_overrides.clear();
    s.manual_overrides.reserve(ov_n);
    for (std::uint32_t i = 0U; i < ov_n; ++i) {
        ManualOverrideRecord ov{};
        if (!r.r_u64(ov.source_event_id) || !r.r_f64(ov.applied_time_s) ||
            !r.r_str(ov.key) || !r.r_str(ov.value)) {
            return false;
        }
        s.manual_overrides.push_back(std::move(ov));
    }
    return true;
}

void write_spec(std::vector<std::uint8_t>& o, const InjectedEventSpec& e) {
    w_u64(o, e.event_id);
    w_u8(o, static_cast<std::uint8_t>(e.kind));
    w_u8(o, static_cast<std::uint8_t>(e.priority));
    w_u32(o, e.priority_tiebreak);
    w_f64(o, e.trigger_time_s);
    w_u64(o, e.trigger_time_ns);
    w_u32(o, static_cast<std::uint32_t>(e.depends_on_event_ids.size()));
    for (const auto dep : e.depends_on_event_ids) {
        w_u64(o, dep);
    }
    w_u8(o, static_cast<std::uint8_t>(e.dependency_mode));
    w_u64(o, e.target_building_id);
    w_u64(o, e.target_floor_id);
    w_u64(o, e.target_room_id);
    w_u64(o, e.target_door_id);
    w_u64(o, e.target_sensor_id);
    w_u64(o, e.target_camera_id);
    w_u64(o, e.target_zone_id);
    w_u64(o, e.target_occupant_id);
    w_u64(o, e.target_firefighter_id);
    w_f64(o, e.magnitude);
    w_f64(o, e.duration_s);
    w_str(o, e.manual_override_key);
    w_str(o, e.manual_override_value);
    w_str(o, e.notes);
    w_str(o, e.environment_tag);
}

[[nodiscard]] bool read_spec(BinReader& r, InjectedEventSpec& e) {
    std::uint8_t kind_u = 0U;
    std::uint8_t prio_u = 0U;
    std::uint8_t mode_u = 0U;
    std::uint32_t dep_n = 0U;
    if (!r.r_u64(e.event_id) || !r.r_u8(kind_u) || !r.r_u8(prio_u) ||
        !r.r_u32(e.priority_tiebreak) || !r.r_f64(e.trigger_time_s) ||
        !r.r_u64(e.trigger_time_ns) || !r.r_u32(dep_n) || dep_n > kMaxEncodedCount) {
        return false;
    }
    if (kind_u >= kInjectedEventKindCount || prio_u > 3U) {
        return false;
    }
    e.kind = static_cast<InjectedEventKind>(kind_u);
    e.priority = static_cast<SimulationEventPriority>(prio_u);
    e.depends_on_event_ids.clear();
    e.depends_on_event_ids.reserve(dep_n);
    for (std::uint32_t i = 0U; i < dep_n; ++i) {
        std::uint64_t dep = 0U;
        if (!r.r_u64(dep)) return false;
        e.depends_on_event_ids.push_back(dep);
    }
    if (!r.r_u8(mode_u) || mode_u > 1U) return false;
    e.dependency_mode = static_cast<DependencyMode>(mode_u);
    return r.r_u64(e.target_building_id) && r.r_u64(e.target_floor_id) &&
           r.r_u64(e.target_room_id) && r.r_u64(e.target_door_id) &&
           r.r_u64(e.target_sensor_id) && r.r_u64(e.target_camera_id) &&
           r.r_u64(e.target_zone_id) && r.r_u64(e.target_occupant_id) &&
           r.r_u64(e.target_firefighter_id) && r.r_f64(e.magnitude) &&
           r.r_f64(e.duration_s) && r.r_str(e.manual_override_key) &&
           r.r_str(e.manual_override_value) && r.r_str(e.notes) &&
           r.r_str(e.environment_tag);
}

std::string json_escape(const std::string& in) {
    std::string out;
    out.reserve(in.size() + 4U);
    for (const char c : in) {
        if (c == '"' || c == '\\') {
            out.push_back('\\');
        }
        if (c == '\n') {
            out += "\\n";
        } else {
            out.push_back(c);
        }
    }
    return out;
}

bool has_cycle_dfs(std::uint64_t node,
                   const std::map<std::uint64_t, std::vector<std::uint64_t>>& adj,
                   std::map<std::uint64_t, int>& state) {
    state[node] = 1; // visiting
    const auto it = adj.find(node);
    if (it != adj.end()) {
        for (const auto dep : it->second) {
            const int ds = state[dep];
            if (ds == 1) {
                return true;
            }
            if (ds == 0 && adj.find(dep) != adj.end() && has_cycle_dfs(dep, adj, state)) {
                return true;
            }
        }
    }
    state[node] = 2; // visited
    return false;
}

std::string to_lower_ascii(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return s;
}

} // namespace

events::SupportedEventKind to_supported_bus_kind(InjectedEventKind kind) noexcept {
    switch (kind) {
        case InjectedEventKind::FireStarts:
        case InjectedEventKind::Explosion:
        case InjectedEventKind::Flashover:
            return events::SupportedEventKind::FireChanged;
        case InjectedEventKind::SmokeAppears:
            return events::SupportedEventKind::SmokeChanged;
        case InjectedEventKind::DoorCloses:
        case InjectedEventKind::DoorOpens:
            return events::SupportedEventKind::BuildingUpdated;
        case InjectedEventKind::PowerFailure:
        case InjectedEventKind::CommunicationLoss:
            return events::SupportedEventKind::EnvironmentChanged;
        case InjectedEventKind::CameraFailure:
        case InjectedEventKind::SensorFailure:
            return events::SupportedEventKind::SensorUpdated;
        case InjectedEventKind::WaterLeakage:
        case InjectedEventKind::GasRelease:
        case InjectedEventKind::VictimCollapse:
            return events::SupportedEventKind::HazardChanged;
        case InjectedEventKind::FirefighterMayday:
        case InjectedEventKind::PassAlarm:
            return events::SupportedEventKind::HealthChanged;
        case InjectedEventKind::ManualOverride:
            return events::SupportedEventKind::ConfigurationChanged;
    }
    return events::SupportedEventKind::Custom;
}

events::EventPriority to_bus_priority(SimulationEventPriority priority) noexcept {
    switch (priority) {
        case SimulationEventPriority::Low: return events::EventPriority::Low;
        case SimulationEventPriority::Normal: return events::EventPriority::Normal;
        case SimulationEventPriority::High: return events::EventPriority::High;
        case SimulationEventPriority::Critical: return events::EventPriority::Critical;
    }
    return events::EventPriority::Normal;
}

std::optional<InjectedEventKind> parse_injected_event_kind(const std::string& name) noexcept {
    const std::string low = to_lower_ascii(name);
    if (low.find("ignition") != std::string::npos || low.find("fire") != std::string::npos) {
        if (low.find("mayday") != std::string::npos) return InjectedEventKind::FirefighterMayday;
        return InjectedEventKind::FireStarts;
    }
    if (low.find("smoke") != std::string::npos) return InjectedEventKind::SmokeAppears;
    if (low.find("doorclose") != std::string::npos || low.find("door_close") != std::string::npos) {
        return InjectedEventKind::DoorCloses;
    }
    if (low.find("dooropen") != std::string::npos || low.find("door_open") != std::string::npos) {
        return InjectedEventKind::DoorOpens;
    }
    if (low.find("power") != std::string::npos) return InjectedEventKind::PowerFailure;
    if (low.find("camera") != std::string::npos) return InjectedEventKind::CameraFailure;
    if (low.find("sensor") != std::string::npos) return InjectedEventKind::SensorFailure;
    if (low.find("comm") != std::string::npos) return InjectedEventKind::CommunicationLoss;
    if (low.find("explos") != std::string::npos || low.find("transformer") != std::string::npos) {
        return InjectedEventKind::Explosion;
    }
    if (low.find("flashover") != std::string::npos) return InjectedEventKind::Flashover;
    if (low.find("water") != std::string::npos || low.find("leak") != std::string::npos) {
        return InjectedEventKind::WaterLeakage;
    }
    if (low.find("gas") != std::string::npos) return InjectedEventKind::GasRelease;
    if (low.find("collapse") != std::string::npos || low.find("victim") != std::string::npos) {
        return InjectedEventKind::VictimCollapse;
    }
    if (low.find("mayday") != std::string::npos) return InjectedEventKind::FirefighterMayday;
    if (low.find("pass") != std::string::npos) return InjectedEventKind::PassAlarm;
    if (low.find("override") != std::string::npos || low.find("manual") != std::string::npos) {
        return InjectedEventKind::ManualOverride;
    }
    return std::nullopt;
}

InjectedEventSpec milestone_to_injected_event(const ScenarioTimelineMilestone& milestone,
                                              std::uint64_t event_id,
                                              std::uint64_t building_id) {
    InjectedEventSpec spec{};
    spec.event_id = event_id;
    spec.kind = parse_injected_event_kind(milestone.event_kind)
                    .value_or(InjectedEventKind::ManualOverride);
    spec.priority = milestone.severity >= 0.85 ? SimulationEventPriority::Critical
                  : milestone.severity >= 0.55 ? SimulationEventPriority::High
                                               : SimulationEventPriority::Normal;
    spec.trigger_time_s = milestone.offset_s;
    spec.target_building_id = building_id;
    spec.target_floor_id = milestone.target_floor_id;
    spec.target_room_id = milestone.target_room_id;
    spec.magnitude = milestone.severity;
    spec.notes = milestone.title + (milestone.payload_summary.empty() ? "" : ": " + milestone.payload_summary);
    if (spec.kind == InjectedEventKind::ManualOverride) {
        spec.manual_override_key = milestone.event_kind;
        spec.manual_override_value = milestone.title;
    }
    spec.environment_tag = kSimulatedEnvironmentTag;
    return spec;
}

EventValidationReport EventInjectionValidator::validate_event(const InjectedEventSpec& spec) {
    EventValidationReport rep{};
    if (spec.environment_tag != kSimulatedEnvironmentTag) {
        rep.errors.push_back("InjectedEventSpec environment_tag must equal SIMULATED");
    }
    if (spec.event_id == 0U) {
        rep.errors.push_back("event_id must be non-zero");
    }
    if (!std::isfinite(spec.trigger_time_s) || spec.trigger_time_s < 0.0) {
        rep.errors.push_back("trigger_time_s must be finite and >= 0");
    }
    if (!std::isfinite(spec.magnitude) || spec.magnitude < 0.0) {
        rep.errors.push_back("magnitude must be finite and >= 0");
    }
    if (!std::isfinite(spec.duration_s) || spec.duration_s < 0.0) {
        rep.errors.push_back("duration_s must be finite and >= 0");
    }
    for (const auto dep : spec.depends_on_event_ids) {
        if (dep == spec.event_id && spec.event_id != 0U) {
            rep.errors.push_back("Event cannot depend on itself");
            break;
        }
    }
    if (spec.kind == InjectedEventKind::ManualOverride && spec.manual_override_key.empty()) {
        rep.errors.push_back("ManualOverride event requires non-empty manual_override_key");
    }
    rep.valid = rep.errors.empty();
    return rep;
}

EventValidationReport EventInjectionValidator::validate_schedule(
    const std::vector<InjectedEventSpec>& schedule) {
    EventValidationReport rep{};
    std::set<std::uint64_t> known_ids;
    std::map<std::uint64_t, std::vector<std::uint64_t>> adj;

    for (const auto& ev : schedule) {
        const auto ev_rep = validate_event(ev);
        for (const auto& err : ev_rep.errors) {
            rep.errors.push_back("event " + std::to_string(ev.event_id) + ": " + err);
        }
        if (ev.event_id != 0U) {
            if (!known_ids.insert(ev.event_id).second) {
                rep.errors.push_back("Duplicate event_id in schedule: " +
                                     std::to_string(ev.event_id));
            }
            adj[ev.event_id] = ev.depends_on_event_ids;
        }
    }

    for (const auto& ev : schedule) {
        for (const auto dep : ev.depends_on_event_ids) {
            if (known_ids.find(dep) == known_ids.end()) {
                rep.errors.push_back("event " + std::to_string(ev.event_id) +
                                     " depends on missing event_id " + std::to_string(dep));
            }
        }
    }

    std::map<std::uint64_t, int> state;
    for (const auto& kv : adj) {
        if (state[kv.first] == 0 && has_cycle_dfs(kv.first, adj, state)) {
            rep.errors.push_back("Circular dependency detected involving event_id " +
                                 std::to_string(kv.first));
            break;
        }
    }

    rep.valid = rep.errors.empty();
    return rep;
}

std::vector<std::uint8_t> EventInjectionReplayCodec::serialize_binary(
    const EventReplayBundle& bundle) {
    std::vector<std::uint8_t> o;
    w_u32(o, kSimulationEventJournalMagic);
    w_u16(o, bundle.version.major);
    w_u16(o, bundle.version.minor);
    w_u16(o, bundle.version.patch);
    w_str(o, bundle.environment_tag);
    w_u64(o, bundle.deterministic_seed);
    w_u64(o, bundle.start_time_ns);
    write_snapshot(o, bundle.baseline_state);

    w_u32(o, static_cast<std::uint32_t>(bundle.scheduled_events.size()));
    for (const auto& ev : bundle.scheduled_events) {
        write_spec(o, ev);
    }

    w_u32(o, static_cast<std::uint32_t>(bundle.journal.size()));
    for (const auto& je : bundle.journal) {
        w_u64(o, je.sequence_number);
        w_u64(o, je.event_id);
        w_u8(o, static_cast<std::uint8_t>(je.kind));
        w_u8(o, static_cast<std::uint8_t>(je.priority));
        w_f64(o, je.dispatched_time_s);
        w_u64(o, je.dispatched_time_ns);
        w_bool(o, je.rolled_back);
        write_snapshot(o, je.prior_state);
    }

    const std::uint64_t checksum = fnv1a_bytes(o.data(), o.size());
    w_u64(o, checksum);
    return o;
}

core::Result<EventReplayBundle> EventInjectionReplayCodec::deserialize_binary(
    const std::vector<std::uint8_t>& bytes) {
    if (bytes.size() < 12U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "FVEJ buffer truncated");
    }
    const std::size_t payload_len = bytes.size() - 8U;
    std::uint64_t expected_sum = 0ULL;
    BinReader tail{bytes, payload_len};
    if (!tail.r_u64(expected_sum)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "FVEJ checksum missing");
    }
    if (fnv1a_bytes(bytes.data(), payload_len) != expected_sum) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "FVEJ checksum mismatch");
    }

    BinReader r{bytes, 0U};
    std::uint32_t magic = 0U;
    if (!r.r_u32(magic) || magic != kSimulationEventJournalMagic) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid FVEJ magic");
    }

    EventReplayBundle bundle{};
    if (!r.r_u16(bundle.version.major) || !r.r_u16(bundle.version.minor) ||
        !r.r_u16(bundle.version.patch) || !r.r_str(bundle.environment_tag) ||
        !r.r_u64(bundle.deterministic_seed) || !r.r_u64(bundle.start_time_ns) ||
        !read_snapshot(r, bundle.baseline_state)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Failed decoding FVEJ header/baseline");
    }

    std::uint32_t ev_n = 0U;
    if (!r.r_u32(ev_n) || ev_n > kMaxEncodedCount) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid FVEJ event count");
    }
    bundle.scheduled_events.reserve(ev_n);
    for (std::uint32_t i = 0U; i < ev_n; ++i) {
        InjectedEventSpec ev{};
        if (!read_spec(r, ev)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Failed decoding FVEJ event spec");
        }
        bundle.scheduled_events.push_back(std::move(ev));
    }

    std::uint32_t j_n = 0U;
    if (!r.r_u32(j_n) || j_n > kMaxEncodedCount) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid FVEJ journal count");
    }
    bundle.journal.reserve(j_n);
    for (std::uint32_t i = 0U; i < j_n; ++i) {
        EventJournalEntry je{};
        std::uint8_t k_u = 0U;
        std::uint8_t p_u = 0U;
        if (!r.r_u64(je.sequence_number) || !r.r_u64(je.event_id) || !r.r_u8(k_u) ||
            !r.r_u8(p_u) || k_u >= kInjectedEventKindCount || p_u > 3U ||
            !r.r_f64(je.dispatched_time_s) || !r.r_u64(je.dispatched_time_ns) ||
            !r.r_bool(je.rolled_back) || !read_snapshot(r, je.prior_state)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Failed decoding FVEJ journal entry");
        }
        je.kind = static_cast<InjectedEventKind>(k_u);
        je.priority = static_cast<SimulationEventPriority>(p_u);
        bundle.journal.push_back(std::move(je));
    }

    if (r.off != payload_len) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Trailing bytes inside FVEJ payload");
    }
    return bundle;
}

std::string EventInjectionReplayCodec::to_json(const EventReplayBundle& bundle) {
    std::ostringstream os;
    os << "{\"version\":\"" << bundle.version.major << "." << bundle.version.minor << "."
       << bundle.version.patch << "\",\"environment_tag\":\"" << json_escape(bundle.environment_tag)
       << "\",\"seed\":" << bundle.deterministic_seed << ",\"scheduled_events\":[";
    for (std::size_t i = 0U; i < bundle.scheduled_events.size(); ++i) {
        const auto& e = bundle.scheduled_events[i];
        if (i > 0U) os << ",";
        os << "{\"event_id\":" << e.event_id << ",\"kind\":\"" << to_string(e.kind)
           << "\",\"priority\":\"" << to_string(e.priority)
           << "\",\"trigger_time_s\":" << e.trigger_time_s << ",\"target_room_id\":"
           << e.target_room_id << "}";
    }
    os << "],\"journal\":[";
    for (std::size_t i = 0U; i < bundle.journal.size(); ++i) {
        const auto& je = bundle.journal[i];
        if (i > 0U) os << ",";
        os << "{\"seq\":" << je.sequence_number << ",\"event_id\":" << je.event_id
           << ",\"kind\":\"" << to_string(je.kind) << "\",\"dispatched_time_s\":"
           << je.dispatched_time_s << ",\"rolled_back\":" << (je.rolled_back ? "true" : "false")
           << "}";
    }
    os << "]}";
    return os.str();
}

core::Status EventInjectionReplayCodec::save_binary_file(const EventReplayBundle& bundle,
                                                         const std::string& file_path) {
    std::ofstream ofs(file_path, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        return core::Status::failure(core::ErrorCode::InternalError,
                                     "Unable to open FVEJ file for writing: " + file_path);
    }
    const auto bytes = serialize_binary(bundle);
    ofs.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    return ofs ? core::Status::success()
               : core::Status::failure(core::ErrorCode::InternalError,
                                       "Failed writing FVEJ file");
}

core::Result<EventReplayBundle> EventInjectionReplayCodec::load_binary_file(
    const std::string& file_path) {
    std::ifstream ifs(file_path, std::ios::binary | std::ios::ate);
    if (!ifs) {
        return core::Status::failure(core::ErrorCode::NotFound,
                                     "Unable to open FVEJ file: " + file_path);
    }
    const auto sz = ifs.tellg();
    if (sz <= 0) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Empty FVEJ file");
    }
    std::vector<std::uint8_t> buf(static_cast<std::size_t>(sz));
    ifs.seekg(0, std::ios::beg);
    ifs.read(reinterpret_cast<char*>(buf.data()), sz);
    if (!ifs) {
        return core::Status::failure(core::ErrorCode::InternalError,
                                     "Failed reading FVEJ file");
    }
    return deserialize_binary(buf);
}

EventInjectionEngine::EventInjectionEngine(std::string engine_id,
                                           std::uint64_t start_time_ns,
                                           std::uint64_t seed)
    : id_(std::move(engine_id)),
      seed_(seed),
      start_time_ns_(start_time_ns),
      sim_clock_(id_ + "-clock", start_time_ns, time::ClockDomain::Steady) {
    baseline_state_.environment_tag = kSimulatedEnvironmentTag;
    current_state_ = baseline_state_;
}

void EventInjectionEngine::attach_event_bus(events::EventBus* bus) noexcept {
    std::lock_guard<std::mutex> lk(mutex_);
    event_bus_ = bus;
}

void EventInjectionEngine::set_baseline_state(SimulationWorldEffectsSnapshot baseline) {
    std::lock_guard<std::mutex> lk(mutex_);
    baseline.environment_tag = kSimulatedEnvironmentTag;
    baseline_state_ = std::move(baseline);
    if (journal_.empty()) {
        current_state_ = baseline_state_;
    }
}

core::Status EventInjectionEngine::schedule_event(InjectedEventSpec spec) {
    const auto rep = EventInjectionValidator::validate_event(spec);
    if (!rep.valid) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                   rep.errors.front());
    }

    std::lock_guard<std::mutex> lk(mutex_);
    if (schedule_.find(spec.event_id) != schedule_.end()) {
        return core::Status::failure(core::ErrorCode::AlreadyExists,
                                   "Duplicate event_id: " + std::to_string(spec.event_id));
    }
    for (const auto dep : spec.depends_on_event_ids) {
        if (schedule_.find(dep) == schedule_.end()) {
            return core::Status::failure(core::ErrorCode::NotFound,
                                       "Missing prerequisite event_id: " + std::to_string(dep));
        }
    }
    if (would_create_cycle_locked(spec)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                   "Circular event dependency detected");
    }
    ManagedEvent me{};
    me.spec = std::move(spec);
    me.status = InjectedEventStatus::Pending;
    schedule_.emplace(me.spec.event_id, std::move(me));
    return core::Status::success();
}

core::Result<EventValidationReport> EventInjectionEngine::schedule_batch(
    std::vector<InjectedEventSpec> specs) {
    std::lock_guard<std::mutex> lk(mutex_);
    std::vector<InjectedEventSpec> combined;
    combined.reserve(schedule_.size() + specs.size());
    for (const auto& kv : schedule_) {
        combined.push_back(kv.second.spec);
    }
    for (const auto& s : specs) {
        combined.push_back(s);
    }
    const auto rep = EventInjectionValidator::validate_schedule(combined);
    if (!rep.valid) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, rep.errors.front());
    }
    for (auto& s : specs) {
        ManagedEvent me{};
        me.spec = std::move(s);
        me.status = InjectedEventStatus::Pending;
        schedule_.emplace(me.spec.event_id, std::move(me));
    }
    return rep;
}

core::Result<std::size_t> EventInjectionEngine::import_scenario_timeline(
    const ScenarioDefinition& scenario,
    std::uint64_t starting_event_id) {
    std::vector<InjectedEventSpec> batch;
    batch.reserve(scenario.timeline.size());
    std::uint64_t next_id = starting_event_id;
    for (const auto& m : scenario.timeline) {
        batch.push_back(milestone_to_injected_event(m, next_id++, scenario.building.building_id));
    }
    const auto res = schedule_batch(std::move(batch));
    if (!res.ok()) {
        return res.status();
    }
    return scenario.timeline.size();
}

core::Result<std::uint64_t> EventInjectionEngine::inject_now(InjectedEventSpec spec) {
    std::lock_guard<std::mutex> lk(mutex_);
    const std::uint64_t now_ns = sim_clock_.now().nanoseconds();
    const double cur_s =
        now_ns >= start_time_ns_
            ? static_cast<double>(now_ns - start_time_ns_) / 1'000'000'000.0
            : 0.0;
    spec.trigger_time_s = cur_s;
    spec.trigger_time_ns = now_ns;

    const auto rep = EventInjectionValidator::validate_event(spec);
    if (!rep.valid) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, rep.errors.front());
    }
    if (schedule_.find(spec.event_id) != schedule_.end()) {
        return core::Status::failure(core::ErrorCode::AlreadyExists,
                                   "Duplicate event_id: " + std::to_string(spec.event_id));
    }
    for (const auto dep : spec.depends_on_event_ids) {
        if (schedule_.find(dep) == schedule_.end()) {
            return core::Status::failure(core::ErrorCode::NotFound,
                                       "Missing prerequisite event_id: " + std::to_string(dep));
        }
    }
    if (!are_dependencies_satisfied_locked(spec)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                   "Event dependencies not yet satisfied for inject_now");
    }

    EventJournalEntry je{};
    je.sequence_number = next_sequence_++;
    je.event_id = spec.event_id;
    je.kind = spec.kind;
    je.priority = spec.priority;
    je.dispatched_time_s = cur_s;
    je.dispatched_time_ns = now_ns;
    je.rolled_back = false;
    je.prior_state = current_state_;
    journal_.push_back(std::move(je));

    apply_event_effect_locked(spec, cur_s);
    emit_bus_event_locked(spec, "injected", cur_s);

    ManagedEvent me{};
    me.spec = std::move(spec);
    me.status = InjectedEventStatus::Executed;
    me.executed_sequence = journal_.back().sequence_number;
    schedule_.emplace(me.spec.event_id, std::move(me));
    return journal_.back().sequence_number;
}

std::size_t EventInjectionEngine::step_until(double target_time_s) {
    if (!std::isfinite(target_time_s) || target_time_s < 0.0) {
        return 0U;
    }

    std::lock_guard<std::mutex> lk(mutex_);
    const std::uint64_t target_ns =
        start_time_ns_ + static_cast<std::uint64_t>(std::llround(target_time_s * 1'000'000'000.0));
    if (target_ns > sim_clock_.now().nanoseconds()) {
        sim_clock_.set_time(time::Timestamp(target_ns, time::ClockDomain::Steady));
    }

    std::size_t dispatched = 0U;
    // Loop because executing an earlier/equal-time event can unlock downstream dependent events.
    while (true) {
        std::vector<std::uint64_t> ready_ids;
        for (const auto& kv : schedule_) {
            const auto& me = kv.second;
            if ((me.status == InjectedEventStatus::Pending ||
                 me.status == InjectedEventStatus::DependencyBlocked) &&
                me.spec.trigger_time_s <= target_time_s) {
                if (are_dependencies_satisfied_locked(me.spec)) {
                    ready_ids.push_back(kv.first);
                }
            }
        }
        if (ready_ids.empty()) {
            break;
        }

        std::sort(ready_ids.begin(), ready_ids.end(),
                  [&](std::uint64_t a, std::uint64_t b) {
                      const auto& ea = schedule_.at(a).spec;
                      const auto& eb = schedule_.at(b).spec;
                      if (std::fabs(ea.trigger_time_s - eb.trigger_time_s) > 1e-12) {
                          return ea.trigger_time_s < eb.trigger_time_s;
                      }
                      if (ea.priority != eb.priority) {
                          return static_cast<std::uint8_t>(ea.priority) >
                                 static_cast<std::uint8_t>(eb.priority);
                      }
                      if (ea.priority_tiebreak != eb.priority_tiebreak) {
                          return ea.priority_tiebreak < eb.priority_tiebreak;
                      }
                      return ea.event_id < eb.event_id;
                  });

        const std::uint64_t chosen_id = ready_ids.front();
        auto& me = schedule_.at(chosen_id);
        const std::uint64_t ev_ns =
            start_time_ns_ +
            static_cast<std::uint64_t>(std::llround(me.spec.trigger_time_s * 1'000'000'000.0));

        EventJournalEntry je{};
        je.sequence_number = next_sequence_++;
        je.event_id = me.spec.event_id;
        je.kind = me.spec.kind;
        je.priority = me.spec.priority;
        je.dispatched_time_s = me.spec.trigger_time_s;
        je.dispatched_time_ns = ev_ns;
        je.rolled_back = false;
        je.prior_state = current_state_;
        journal_.push_back(std::move(je));

        apply_event_effect_locked(me.spec, me.spec.trigger_time_s);
        emit_bus_event_locked(me.spec, "triggered", me.spec.trigger_time_s);

        me.status = InjectedEventStatus::Executed;
        me.executed_sequence = journal_.back().sequence_number;
        ++dispatched;
    }

    // Mark remaining overdue events whose dependencies are not met as DependencyBlocked.
    for (auto& kv : schedule_) {
        auto& me = kv.second;
        if (me.status == InjectedEventStatus::Pending &&
            me.spec.trigger_time_s <= target_time_s &&
            !are_dependencies_satisfied_locked(me.spec)) {
            me.status = InjectedEventStatus::DependencyBlocked;
        }
    }
    return dispatched;
}

std::size_t EventInjectionEngine::step_by(double dt_seconds) {
    if (!std::isfinite(dt_seconds) || dt_seconds < 0.0) {
        return 0U;
    }
    const double target = elapsed_seconds() + dt_seconds;
    return step_until(target);
}

core::Status EventInjectionEngine::rollback_last() {
    std::lock_guard<std::mutex> lk(mutex_);
    for (auto it = journal_.rbegin(); it != journal_.rend(); ++it) {
        if (!it->rolled_back) {
            it->rolled_back = true;
            current_state_ = it->prior_state;
            auto sit = schedule_.find(it->event_id);
            if (sit != schedule_.end()) {
                sit->second.status = InjectedEventStatus::RolledBack;
                emit_bus_event_locked(sit->second.spec, "rolled_back", it->dispatched_time_s);
            }
            ++rollback_count_;
            return core::Status::success();
        }
    }
    return core::Status::failure(core::ErrorCode::NotFound, "No active journal entry to roll back");
}

core::Result<std::size_t> EventInjectionEngine::rollback_to_sequence(
    std::uint64_t target_sequence) {
    std::lock_guard<std::mutex> lk(mutex_);
    std::size_t reverted = 0U;
    for (auto it = journal_.rbegin(); it != journal_.rend(); ++it) {
        if (!it->rolled_back && it->sequence_number > target_sequence) {
            it->rolled_back = true;
            current_state_ = it->prior_state;
            auto sit = schedule_.find(it->event_id);
            if (sit != schedule_.end()) {
                sit->second.status = InjectedEventStatus::RolledBack;
                emit_bus_event_locked(sit->second.spec, "rolled_back", it->dispatched_time_s);
            }
            ++reverted;
        }
    }
    if (reverted > 0U) {
        ++rollback_count_;
    }
    return reverted;
}

core::Result<std::size_t> EventInjectionEngine::rollback_event(std::uint64_t event_id) {
    std::lock_guard<std::mutex> lk(mutex_);
    const auto sit = schedule_.find(event_id);
    if (sit == schedule_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound, "Event not found in schedule");
    }
    return replay_journal_filtering_locked(event_id);
}

core::Result<std::size_t> EventInjectionEngine::replay_journal_filtering_locked(
    std::uint64_t excluded_event_id) {
    bool found_active = false;
    for (auto& je : journal_) {
        if (je.event_id == excluded_event_id && !je.rolled_back) {
            je.rolled_back = true;
            found_active = true;
        }
    }
    if (!found_active) {
        return core::Status::failure(core::ErrorCode::NotFound,
                                   "Event is not currently active in journal");
    }

    if (auto sit = schedule_.find(excluded_event_id); sit != schedule_.end()) {
        sit->second.status = InjectedEventStatus::RolledBack;
        emit_bus_event_locked(sit->second.spec, "rolled_back", sit->second.spec.trigger_time_s);
    }

    // Reconstruct state deterministically from baseline over remaining non-rolled-back entries,
    // cascading rollback to downstream dependents whose required dependency is no longer active.
    current_state_ = baseline_state_;
    std::size_t reverted = 1U;
    for (auto& kv : schedule_) {
        if (kv.second.status == InjectedEventStatus::Executed) {
            kv.second.status = InjectedEventStatus::Pending;
        }
    }

    for (auto& je : journal_) {
        if (je.rolled_back) {
            continue;
        }
        auto sit = schedule_.find(je.event_id);
        if (sit == schedule_.end()) {
            je.rolled_back = true;
            ++reverted;
            continue;
        }
        if (!are_dependencies_satisfied_locked(sit->second.spec)) {
            je.rolled_back = true;
            sit->second.status = InjectedEventStatus::RolledBack;
            ++reverted;
            continue;
        }
        je.prior_state = current_state_;
        apply_event_effect_locked(sit->second.spec, je.dispatched_time_s);
        sit->second.status = InjectedEventStatus::Executed;
    }

    ++rollback_count_;
    return reverted;
}

void EventInjectionEngine::reset_for_replay() {
    std::lock_guard<std::mutex> lk(mutex_);
    current_state_ = baseline_state_;
    journal_.clear();
    next_sequence_ = 1U;
    sim_clock_.set_time(time::Timestamp(start_time_ns_, time::ClockDomain::Steady));
    for (auto& kv : schedule_) {
        kv.second.status = InjectedEventStatus::Pending;
        kv.second.executed_sequence = 0U;
    }
    ++replay_count_;
}

void EventInjectionEngine::clear() {
    std::lock_guard<std::mutex> lk(mutex_);
    schedule_.clear();
    journal_.clear();
    current_state_ = baseline_state_;
    next_sequence_ = 1U;
    sim_clock_.set_time(time::Timestamp(start_time_ns_, time::ClockDomain::Steady));
}

core::Status EventInjectionEngine::load_replay_bundle(const EventReplayBundle& bundle) {
    if (!bundle.is_valid()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                   "Replay bundle must have SIMULATED provenance");
    }
    const auto rep = EventInjectionValidator::validate_schedule(bundle.scheduled_events);
    if (!rep.valid) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, rep.errors.front());
    }

    std::lock_guard<std::mutex> lk(mutex_);
    seed_ = bundle.deterministic_seed;
    start_time_ns_ = bundle.start_time_ns;
    baseline_state_ = bundle.baseline_state;
    current_state_ = bundle.baseline_state;
    schedule_.clear();
    journal_.clear();
    next_sequence_ = 1U;
    sim_clock_.set_time(time::Timestamp(start_time_ns_, time::ClockDomain::Steady));

    for (const auto& s : bundle.scheduled_events) {
        ManagedEvent me{};
        me.spec = s;
        me.status = InjectedEventStatus::Pending;
        schedule_.emplace(s.event_id, std::move(me));
    }
    ++replay_count_;
    return core::Status::success();
}

EventReplayBundle EventInjectionEngine::export_replay_bundle() const {
    std::lock_guard<std::mutex> lk(mutex_);
    EventReplayBundle bundle{};
    bundle.version = kSimulationEventJournalVersion;
    bundle.environment_tag = kSimulatedEnvironmentTag;
    bundle.deterministic_seed = seed_;
    bundle.start_time_ns = start_time_ns_;
    bundle.baseline_state = baseline_state_;
    bundle.scheduled_events.reserve(schedule_.size());
    for (const auto& kv : schedule_) {
        bundle.scheduled_events.push_back(kv.second.spec);
    }
    bundle.journal = journal_;
    return bundle;
}

SimulationWorldEffectsSnapshot EventInjectionEngine::world_effects() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return current_state_;
}

std::vector<EventJournalEntry> EventInjectionEngine::journal() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return journal_;
}

std::vector<InjectedEventSpec> EventInjectionEngine::scheduled_events() const {
    std::lock_guard<std::mutex> lk(mutex_);
    std::vector<InjectedEventSpec> out;
    out.reserve(schedule_.size());
    for (const auto& kv : schedule_) {
        out.push_back(kv.second.spec);
    }
    return out;
}

std::optional<InjectedEventStatus> EventInjectionEngine::event_status(
    std::uint64_t event_id) const {
    std::lock_guard<std::mutex> lk(mutex_);
    const auto it = schedule_.find(event_id);
    if (it == schedule_.end()) {
        return std::nullopt;
    }
    return it->second.status;
}

EventInjectionStats EventInjectionEngine::statistics() const {
    std::lock_guard<std::mutex> lk(mutex_);
    EventInjectionStats st{};
    st.scheduled_count = schedule_.size();
    for (const auto& kv : schedule_) {
        switch (kv.second.status) {
            case InjectedEventStatus::Pending: ++st.pending_count; break;
            case InjectedEventStatus::Executed: ++st.executed_count; break;
            case InjectedEventStatus::RolledBack: ++st.rolled_back_count; break;
            case InjectedEventStatus::DependencyBlocked: ++st.dependency_blocked_count; break;
        }
    }
    st.bus_published_count = bus_published_count_;
    st.bus_rejected_count = bus_rejected_count_;
    st.rollback_count = rollback_count_;
    st.replay_count = replay_count_;
    st.last_sequence_number = next_sequence_ > 1U ? next_sequence_ - 1U : 0U;
    return st;
}

time::Timestamp EventInjectionEngine::simulation_time() const noexcept {
    return sim_clock_.now();
}

double EventInjectionEngine::elapsed_seconds() const noexcept {
    const std::uint64_t now_ns = sim_clock_.now().nanoseconds();
    if (now_ns <= start_time_ns_) {
        return 0.0;
    }
    return static_cast<double>(now_ns - start_time_ns_) / 1'000'000'000.0;
}

bool EventInjectionEngine::are_dependencies_satisfied_locked(
    const InjectedEventSpec& spec) const {
    if (spec.depends_on_event_ids.empty()) {
        return true;
    }
    if (spec.dependency_mode == DependencyMode::AllRequired) {
        for (const auto dep : spec.depends_on_event_ids) {
            const auto it = schedule_.find(dep);
            if (it == schedule_.end() || it->second.status != InjectedEventStatus::Executed) {
                return false;
            }
        }
        return true;
    }
    for (const auto dep : spec.depends_on_event_ids) {
        const auto it = schedule_.find(dep);
        if (it != schedule_.end() && it->second.status == InjectedEventStatus::Executed) {
            return true;
        }
    }
    return false;
}

bool EventInjectionEngine::would_create_cycle_locked(const InjectedEventSpec& candidate) const {
    std::map<std::uint64_t, std::vector<std::uint64_t>> adj;
    for (const auto& kv : schedule_) {
        adj[kv.first] = kv.second.spec.depends_on_event_ids;
    }
    adj[candidate.event_id] = candidate.depends_on_event_ids;
    std::map<std::uint64_t, int> state;
    return has_cycle_dfs(candidate.event_id, adj, state);
}

void EventInjectionEngine::apply_event_effect_locked(const InjectedEventSpec& spec,
                                                     double time_s) {
    auto ensure_room = [&](std::uint64_t rid) -> RoomEventEffectState& {
        auto& ref = current_state_.room_effects[rid];
        ref.room_id = rid;
        return ref;
    };

    switch (spec.kind) {
        case InjectedEventKind::FireStarts: {
            if (spec.target_room_id != 0U) {
                auto& r = ensure_room(spec.target_room_id);
                r.has_active_fire = true;
                r.fire_intensity_kw += std::max(50.0, spec.magnitude * 500.0);
            }
            break;
        }
        case InjectedEventKind::SmokeAppears: {
            if (spec.target_room_id != 0U) {
                auto& r = ensure_room(spec.target_room_id);
                r.smoke_density_ratio = std::min(1.0, r.smoke_density_ratio + std::max(0.1, spec.magnitude));
            }
            break;
        }
        case InjectedEventKind::DoorCloses: {
            const std::uint64_t did =
                spec.target_door_id != 0U ? spec.target_door_id : spec.target_room_id;
            if (did != 0U) {
                current_state_.door_open_states[did] = false;
            }
            break;
        }
        case InjectedEventKind::DoorOpens: {
            const std::uint64_t did =
                spec.target_door_id != 0U ? spec.target_door_id : spec.target_room_id;
            if (did != 0U) {
                current_state_.door_open_states[did] = true;
            }
            break;
        }
        case InjectedEventKind::PowerFailure: {
            if (spec.target_floor_id != 0U) {
                push_unique_u64(current_state_.power_failed_floors, spec.target_floor_id);
            } else {
                current_state_.global_power_failed = true;
            }
            if (spec.target_room_id != 0U) {
                ensure_room(spec.target_room_id).power_lost = true;
            }
            break;
        }
        case InjectedEventKind::CameraFailure:
            push_unique_u64(current_state_.failed_camera_ids,
                            spec.target_camera_id != 0U ? spec.target_camera_id : spec.event_id);
            break;
        case InjectedEventKind::SensorFailure:
            push_unique_u64(current_state_.failed_sensor_ids,
                            spec.target_sensor_id != 0U ? spec.target_sensor_id : spec.event_id);
            break;
        case InjectedEventKind::CommunicationLoss:
            push_unique_u64(current_state_.comm_loss_zones,
                            spec.target_zone_id != 0U ? spec.target_zone_id : spec.target_floor_id);
            break;
        case InjectedEventKind::Explosion: {
            if (spec.target_room_id != 0U) {
                auto& r = ensure_room(spec.target_room_id);
                r.has_active_fire = true;
                r.fire_intensity_kw += std::max(500.0, spec.magnitude * 2500.0);
                r.explosion_damage_ratio =
                    std::min(1.0, r.explosion_damage_ratio + std::max(0.25, spec.magnitude));
                r.smoke_density_ratio = std::min(1.0, r.smoke_density_ratio + 0.6);
            }
            break;
        }
        case InjectedEventKind::Flashover: {
            if (spec.target_room_id != 0U) {
                auto& r = ensure_room(spec.target_room_id);
                r.has_active_fire = true;
                r.flashover_occurred = true;
                r.fire_intensity_kw = std::max(r.fire_intensity_kw, 4000.0 * std::max(1.0, spec.magnitude));
                r.smoke_density_ratio = 1.0;
            }
            break;
        }
        case InjectedEventKind::WaterLeakage: {
            if (spec.target_room_id != 0U) {
                ensure_room(spec.target_room_id).water_depth_m += std::max(0.05, spec.magnitude * 0.25);
            }
            break;
        }
        case InjectedEventKind::GasRelease: {
            if (spec.target_room_id != 0U) {
                ensure_room(spec.target_room_id).gas_ppm += std::max(100.0, spec.magnitude * 1000.0);
            }
            break;
        }
        case InjectedEventKind::VictimCollapse:
            push_unique_u64(current_state_.collapsed_occupant_ids,
                            spec.target_occupant_id != 0U ? spec.target_occupant_id : spec.event_id);
            break;
        case InjectedEventKind::FirefighterMayday:
            push_unique_u64(current_state_.mayday_firefighter_ids,
                            spec.target_firefighter_id != 0U ? spec.target_firefighter_id : spec.event_id);
            break;
        case InjectedEventKind::PassAlarm:
            push_unique_u64(current_state_.pass_alarm_firefighter_ids,
                            spec.target_firefighter_id != 0U ? spec.target_firefighter_id : spec.event_id);
            break;
        case InjectedEventKind::ManualOverride: {
            ManualOverrideRecord rec{};
            rec.source_event_id = spec.event_id;
            rec.applied_time_s = time_s;
            rec.key = spec.manual_override_key;
            rec.value = spec.manual_override_value;
            current_state_.manual_overrides.push_back(std::move(rec));
            break;
        }
    }
}

void EventInjectionEngine::emit_bus_event_locked(const InjectedEventSpec& spec,
                                                 const char* action,
                                                 double time_s) {
    if (event_bus_ == nullptr) {
        return;
    }
    const std::uint64_t ts_ns =
        start_time_ns_ + static_cast<std::uint64_t>(std::llround(time_s * 1'000'000'000.0));
    events::EventSource src{"firevision.simulation.event_injector", id_, spec.event_id};
    events::BusEvent ev = events::make_bus_event(
        to_supported_bus_kind(spec.kind),
        std::move(src),
        time::Timestamp(ts_ns, time::ClockDomain::Steady),
        to_bus_priority(spec.priority),
        std::string(to_string(spec.kind)) + " (" + action + ")",
        spec.event_id);
    ev.metadata.attributes.emplace_back("environment", kSimulatedEnvironmentTag);
    ev.metadata.attributes.emplace_back("injected_kind", to_string(spec.kind));
    ev.metadata.attributes.emplace_back("action", action);

    const auto res = event_bus_->publish_event(std::move(ev));
    if (res.accepted) {
        ++bus_published_count_;
    } else {
        ++bus_rejected_count_;
    }
}

} // namespace firevision::simulation
