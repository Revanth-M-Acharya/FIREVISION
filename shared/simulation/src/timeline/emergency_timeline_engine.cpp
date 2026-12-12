#include "firevision/simulation/timeline/emergency_timeline_engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <sstream>
#include <utility>

namespace firevision::simulation {

namespace {

constexpr std::uint32_t kMaxTraceItems = 1000000U;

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
    std::uint64_t bits = 0ULL;
    std::memcpy(&bits, &v, sizeof(bits));
    w_u64(o, bits);
}

void w_str(std::vector<std::uint8_t>& o, const std::string& s) {
    w_u32(o, static_cast<std::uint32_t>(s.size()));
    o.insert(o.end(), s.begin(), s.end());
}

struct TraceBinReader {
    const std::vector<std::uint8_t>& buf;
    std::size_t off{0U};

    [[nodiscard]] bool has(std::size_t n) const noexcept { return off + n <= buf.size(); }

    bool r_u8(std::uint8_t& out) noexcept {
        if (!has(1U)) return false;
        out = buf[off++];
        return true;
    }
    bool r_bool(bool& out) noexcept {
        std::uint8_t v = 0U;
        if (!r_u8(v)) return false;
        out = (v != 0U);
        return true;
    }
    bool r_u16(std::uint16_t& out) noexcept {
        if (!has(2U)) return false;
        out = static_cast<std::uint16_t>((static_cast<std::uint16_t>(buf[off]) << 8U) |
                                         static_cast<std::uint16_t>(buf[off + 1U]));
        off += 2U;
        return true;
    }
    bool r_u32(std::uint32_t& out) noexcept {
        if (!has(4U)) return false;
        out = 0U;
        for (std::size_t i = 0U; i < 4U; ++i) {
            out = (out << 8U) | static_cast<std::uint32_t>(buf[off + i]);
        }
        off += 4U;
        return true;
    }
    bool r_u64(std::uint64_t& out) noexcept {
        if (!has(8U)) return false;
        out = 0ULL;
        for (std::size_t i = 0U; i < 8U; ++i) {
            out = (out << 8ULL) | static_cast<std::uint64_t>(buf[off + i]);
        }
        off += 8U;
        return true;
    }
    bool r_f64(double& out) noexcept {
        std::uint64_t bits = 0ULL;
        if (!r_u64(bits)) return false;
        std::memcpy(&out, &bits, sizeof(out));
        return true;
    }
    bool r_str(std::string& out) {
        std::uint32_t len = 0U;
        if (!r_u32(len) || len > kMaxTraceItems || !has(len)) return false;
        out.assign(reinterpret_cast<const char*>(buf.data() + off), len);
        off += len;
        return true;
    }
};

} // namespace

std::vector<std::uint8_t> TimelineTraceCodec::serialize_binary(
    const IncidentTimelineTrace& tr) {
    std::vector<std::uint8_t> o;
    w_u32(o, kSimulationTimelineMagic);
    w_u16(o, tr.version.major);
    w_u16(o, tr.version.minor);
    w_u16(o, tr.version.patch);
    w_str(o, tr.environment_tag);
    w_u64(o, tr.scenario_id);
    w_str(o, tr.scenario_name);
    w_f64(o, tr.total_elapsed_s);
    w_u64(o, tr.total_ticks);
    w_u8(o, static_cast<std::uint8_t>(tr.final_status));
    w_f64(o, tr.final_scenario_score);

    w_u32(o, static_cast<std::uint32_t>(tr.final_fire_metrics.burning_rooms));
    w_f64(o, tr.final_fire_metrics.max_temperature_c);
    w_u32(o, static_cast<std::uint32_t>(tr.final_human_metrics.evacuated_count));
    w_u32(o, static_cast<std::uint32_t>(tr.final_human_metrics.total_agents));

    w_u32(o, static_cast<std::uint32_t>(tr.milestones.size()));
    for (const auto& m : tr.milestones) {
        w_u64(o, m.event_id);
        w_f64(o, m.offset_s);
        w_str(o, m.event_kind);
        w_str(o, m.title);
        w_u64(o, m.target_room_id);
        w_f64(o, m.severity);
        w_bool(o, m.triggered);
        w_f64(o, m.triggered_at_s);
    }

    w_u32(o, static_cast<std::uint32_t>(tr.checkpoints.size()));
    for (const auto& cp : tr.checkpoints) {
        w_u64(o, cp.checkpoint_id);
        w_str(o, cp.label);
        w_u64(o, cp.tick_index);
        w_f64(o, cp.elapsed_s);
        w_str(o, cp.environment_tag);
        w_u8(o, static_cast<std::uint8_t>(cp.outcome_status));
        w_u32(o, static_cast<std::uint32_t>(cp.fire_metrics.burning_rooms));
        w_u32(o, static_cast<std::uint32_t>(cp.human_metrics.evacuated_count));
    }

    w_u64(o, fnv1a_bytes(o.data(), o.size()));
    return o;
}

core::Result<IncidentTimelineTrace> TimelineTraceCodec::deserialize_binary(
    const std::vector<std::uint8_t>& bytes) {
    if (bytes.size() < 12U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "FVTL buffer truncated");
    }
    const std::size_t body_len = bytes.size() - 8U;
    TraceBinReader tail{bytes, body_len};
    std::uint64_t expected = 0ULL;
    if (!tail.r_u64(expected) || fnv1a_bytes(bytes.data(), body_len) != expected) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "FVTL checksum mismatch");
    }

    TraceBinReader r{bytes, 0U};
    std::uint32_t magic = 0U;
    if (!r.r_u32(magic) || magic != kSimulationTimelineMagic) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid FVTL magic");
    }

    IncidentTimelineTrace tr{};
    std::uint8_t st_u = 0U;
    std::uint32_t b_cnt = 0U, ev_cnt = 0U, tot_ag = 0U;
    double max_tc = 22.0;
    if (!r.r_u16(tr.version.major) || !r.r_u16(tr.version.minor) ||
        !r.r_u16(tr.version.patch) || !r.r_str(tr.environment_tag) ||
        !r.r_u64(tr.scenario_id) || !r.r_str(tr.scenario_name) ||
        !r.r_f64(tr.total_elapsed_s) || !r.r_u64(tr.total_ticks) || !r.r_u8(st_u) ||
        !r.r_f64(tr.final_scenario_score) || !r.r_u32(b_cnt) || !r.r_f64(max_tc) ||
        !r.r_u32(ev_cnt) || !r.r_u32(tot_ag)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Failed decoding FVTL header");
    }
    tr.final_status = static_cast<ScenarioExecutionStatus>(st_u);
    tr.final_fire_metrics.burning_rooms = b_cnt;
    tr.final_fire_metrics.max_temperature_c = max_tc;
    tr.final_human_metrics.evacuated_count = ev_cnt;
    tr.final_human_metrics.total_agents = tot_ag;

    std::uint32_t ms_n = 0U;
    if (!r.r_u32(ms_n) || ms_n > kMaxTraceItems) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid FVTL milestone count");
    }
    tr.milestones.reserve(ms_n);
    for (std::uint32_t i = 0U; i < ms_n; ++i) {
        IncidentTimelineMilestoneState m{};
        if (!r.r_u64(m.event_id) || !r.r_f64(m.offset_s) || !r.r_str(m.event_kind) ||
            !r.r_str(m.title) || !r.r_u64(m.target_room_id) || !r.r_f64(m.severity) ||
            !r.r_bool(m.triggered) || !r.r_f64(m.triggered_at_s)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated FVTL milestone");
        }
        tr.milestones.push_back(std::move(m));
    }

    std::uint32_t cp_n = 0U;
    if (!r.r_u32(cp_n) || cp_n > kMaxTraceItems) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid FVTL checkpoint count");
    }
    tr.checkpoints.reserve(cp_n);
    for (std::uint32_t i = 0U; i < cp_n; ++i) {
        TimelineCheckpoint cp{};
        std::uint8_t cp_st = 0U;
        std::uint32_t cp_b = 0U, cp_ev = 0U;
        if (!r.r_u64(cp.checkpoint_id) || !r.r_str(cp.label) || !r.r_u64(cp.tick_index) ||
            !r.r_f64(cp.elapsed_s) || !r.r_str(cp.environment_tag) || !r.r_u8(cp_st) ||
            !r.r_u32(cp_b) || !r.r_u32(cp_ev)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated FVTL checkpoint");
        }
        cp.outcome_status = static_cast<ScenarioExecutionStatus>(cp_st);
        cp.fire_metrics.burning_rooms = cp_b;
        cp.human_metrics.evacuated_count = cp_ev;
        tr.checkpoints.push_back(std::move(cp));
    }
    if (r.off != body_len) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Trailing bytes in FVTL payload");
    }
    return tr;
}

std::string TimelineTraceCodec::to_json(const IncidentTimelineTrace& tr) {
    std::ostringstream os;
    os << "{\"version\":\"" << tr.version.major << "." << tr.version.minor << "." << tr.version.patch
       << "\",\"environment_tag\":\"" << tr.environment_tag
       << "\",\"scenario_id\":" << tr.scenario_id
       << ",\"total_elapsed_s\":" << tr.total_elapsed_s
       << ",\"total_ticks\":" << tr.total_ticks
       << ",\"final_scenario_score\":" << tr.final_scenario_score
       << ",\"milestones\":" << tr.milestones.size()
       << ",\"checkpoints\":" << tr.checkpoints.size() << "}";
    return os.str();
}

core::Status TimelineTraceCodec::save_binary_file(const IncidentTimelineTrace& trace,
                                                  const std::string& file_path) {
    std::ofstream ofs(file_path, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        return core::Status::failure(core::ErrorCode::InternalError,
                                     "Unable to open FVTL file for writing");
    }
    const auto bytes = serialize_binary(trace);
    ofs.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    return ofs ? core::Status::success()
               : core::Status::failure(core::ErrorCode::InternalError, "Failed writing FVTL file");
}

core::Result<IncidentTimelineTrace> TimelineTraceCodec::load_binary_file(
    const std::string& file_path) {
    std::ifstream ifs(file_path, std::ios::binary | std::ios::ate);
    if (!ifs) {
        return core::Status::failure(core::ErrorCode::NotFound, "Unable to open FVTL file");
    }
    const auto sz = ifs.tellg();
    if (sz <= 0) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Empty FVTL file");
    }
    std::vector<std::uint8_t> buf(static_cast<std::size_t>(sz));
    ifs.seekg(0, std::ios::beg);
    ifs.read(reinterpret_cast<char*>(buf.data()), sz);
    if (!ifs) {
        return core::Status::failure(core::ErrorCode::InternalError, "Failed reading FVTL file");
    }
    return deserialize_binary(buf);
}

EmergencyTimelineEngine::EmergencyTimelineEngine(std::string engine_id, TimelineConfig config)
    : id_(std::move(engine_id)),
      config_(config),
      scenario_engine_(id_ + "-scenario"),
      event_engine_(id_ + "-events"),
      sensor_sim_(id_ + "-sensors"),
      human_sim_(id_ + "-humans"),
      fire_sim_(id_ + "-fire") {}

void EmergencyTimelineEngine::attach_event_bus(events::EventBus* bus) noexcept {
    std::lock_guard<std::mutex> lk(mutex_);
    event_bus_ = bus;
    event_engine_.attach_event_bus(bus);
    sensor_sim_.attach_event_bus(bus);
    human_sim_.attach_event_bus(bus);
    fire_sim_.attach_event_bus(bus);
}

core::Status EmergencyTimelineEngine::initialize(const ScenarioDefinition& scenario) {
    const auto rep = ScenarioValidator::validate(scenario);
    if (!rep.valid) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     rep.errors.empty() ? "Invalid scenario" : rep.errors.front());
    }
    std::lock_guard<std::mutex> lk(mutex_);
    active_def_ = scenario;
    extra_runtime_events_.clear();
    return reinitialize_from_stored_locked();
}

core::Status EmergencyTimelineEngine::initialize_preset(ScenarioPresetKind preset,
                                                          std::uint64_t seed) {
    return initialize(ScenarioCatalog::create_preset(preset, seed));
}

core::Status EmergencyTimelineEngine::reinitialize_from_stored_locked() {
    if (!active_def_.has_value()) {
        return core::Status::failure(core::ErrorCode::NotInitialized, "No active scenario stored");
    }
    const auto& sc = *active_def_;

    const auto reg = scenario_engine_.register_scenario(sc);
    if (!reg.ok()) {
        return reg.status();
    }
    const auto act = scenario_engine_.activate_scenario(sc.scenario_id);
    if (!act.ok()) {
        return act;
    }
    const auto fac_res = scenario_engine_.build_facility_snapshot();
    if (!fac_res.ok()) {
        return fac_res.status();
    }
    active_facility_ = fac_res.value();

    event_engine_.clear();
    const auto imp = event_engine_.import_scenario_timeline(sc, 10000ULL);
    if (!imp.ok()) {
        return imp.status();
    }
    for (const auto& extra : extra_runtime_events_) {
        const auto sres = event_engine_.schedule_event(extra);
        if (!sres.ok()) {
            return sres;
        }
    }

    sensor_sim_.clear();
    const auto sreg = sensor_sim_.register_from_facility(*active_facility_);
    if (!sreg.ok()) {
        return sreg.status();
    }

    const auto hinit = human_sim_.init_from_facility(*active_facility_);
    if (!hinit.ok()) {
        return hinit;
    }

    const auto finit = fire_sim_.init_from_scenario(sc, *active_facility_);
    if (!finit.ok()) {
        return finit;
    }

    milestones_.clear();
    std::uint64_t next_id = 10000ULL;
    for (const auto& m : sc.timeline) {
        IncidentTimelineMilestoneState st{};
        st.event_id = next_id++;
        st.offset_s = m.offset_s;
        st.event_kind = m.event_kind;
        st.title = m.title;
        st.target_room_id = m.target_room_id;
        st.severity = m.severity;
        st.triggered = false;
        milestones_.push_back(std::move(st));
    }

    checkpoints_.clear();
    latest_tick_.reset();
    latest_sensor_frames_.clear();
    elapsed_s_ = 0.0;
    tick_index_ = 0U;
    next_checkpoint_id_ = 1U;
    next_checkpoint_s_ = std::max(1.0, config_.auto_checkpoint_interval_s);
    playback_state_ = TimelinePlaybackState::Ready;
    record_checkpoint_locked("initial");
    return core::Status::success();
}

core::Status EmergencyTimelineEngine::start() {
    std::lock_guard<std::mutex> lk(mutex_);
    if (!active_def_.has_value()) {
        return core::Status::failure(core::ErrorCode::NotInitialized, "Initialize scenario first");
    }
    playback_state_ = TimelinePlaybackState::Running;
    return core::Status::success();
}

void EmergencyTimelineEngine::pause() {
    std::lock_guard<std::mutex> lk(mutex_);
    if (playback_state_ == TimelinePlaybackState::Running) {
        playback_state_ = TimelinePlaybackState::Paused;
    }
}

core::Status EmergencyTimelineEngine::resume() {
    std::lock_guard<std::mutex> lk(mutex_);
    if (!active_def_.has_value()) {
        return core::Status::failure(core::ErrorCode::NotInitialized, "Initialize scenario first");
    }
    if (playback_state_ == TimelinePlaybackState::Paused ||
        playback_state_ == TimelinePlaybackState::Ready) {
        playback_state_ = TimelinePlaybackState::Running;
    }
    return core::Status::success();
}

void EmergencyTimelineEngine::stop() {
    std::lock_guard<std::mutex> lk(mutex_);
    playback_state_ = TimelinePlaybackState::Completed;
}

core::Status EmergencyTimelineEngine::set_time_scale(double scale) {
    if (!std::isfinite(scale) || scale < 0.05 || scale > 100.0) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "time_scale must be in [0.05, 100.0]");
    }
    std::lock_guard<std::mutex> lk(mutex_);
    config_.time_scale = scale;
    return core::Status::success();
}

core::Result<TimelineTickFrame> EmergencyTimelineEngine::step(double dt_seconds) {
    std::lock_guard<std::mutex> lk(mutex_);
    return step_locked(dt_seconds);
}

core::Result<TimelineTickFrame> EmergencyTimelineEngine::step_locked(double raw_dt_s) {
    if (!active_def_.has_value()) {
        return core::Status::failure(core::ErrorCode::NotInitialized, "Initialize scenario first");
    }
    const double base_dt = raw_dt_s > 0.0 ? raw_dt_s : config_.default_step_dt_s;
    if (!std::isfinite(base_dt) || base_dt <= 0.0) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid step dt_seconds");
    }
    if (playback_state_ == TimelinePlaybackState::Ready ||
        playback_state_ == TimelinePlaybackState::Paused) {
        playback_state_ = TimelinePlaybackState::Running;
    }

    const double scaled_dt = base_dt * config_.time_scale;
    elapsed_s_ += scaled_dt;
    ++tick_index_;

    scenario_engine_.step_clock(scaled_dt);
    (void)event_engine_.step_by(scaled_dt);
    const auto effects = event_engine_.world_effects();

    std::vector<std::uint64_t> newly_trig;
    for (auto& m : milestones_) {
        if (!m.triggered) {
            const auto st = event_engine_.event_status(m.event_id);
            if (st == InjectedEventStatus::Executed) {
                m.triggered = true;
                m.triggered_at_s = elapsed_s_;
                newly_trig.push_back(m.event_id);
            }
        }
    }

    fire_sim_.step(scaled_dt, effects);
    const auto h_haz = fire_sim_.export_to_human_hazards(hazards_from_world_effects(effects));
    human_sim_.step(scaled_dt, h_haz);

    auto stim = fire_sim_.export_to_stimulus();
    stim = human_sim_.export_to_stimulus(stim);
    stim = apply_event_effects_to_stimulus(stim, effects);
    auto emitted = sensor_sim_.step(scaled_dt, stim);

    const auto f_met = fire_sim_.metrics();
    const auto h_met = human_sim_.metrics();
    const auto s_stat = sensor_sim_.statistics();

    ScenarioOutcomeInputs oin{};
    oin.elapsed_s = elapsed_s_;
    std::size_t rem_occ = 0U, casualties = 0U, unresolved_md = 0U;
    double min_scba = 290.0;
    for (const auto& ag : human_sim_.agents()) {
        if (ag.role == sensors::TrackedPersonRole::Firefighter) {
            min_scba = std::min(min_scba, ag.scba_pressure_bar);
            if (ag.mayday) ++unresolved_md;
        } else if (!ag.evacuated) {
            ++rem_occ;
            if (ag.collapsed || ag.health_percent <= 0.0) ++casualties;
        }
    }
    oin.evacuated_occupants = h_met.evacuated_count;
    oin.remaining_occupants = rem_occ;
    oin.trapped_occupants = h_met.trapped_count;
    oin.casualties_count = casualties;
    oin.active_fire_rooms = f_met.burning_rooms;
    oin.fire_growth_rooms = f_met.flashover_rooms;
    oin.max_room_temperature_k = f_met.max_temperature_c + 273.15;
    oin.unresolved_maydays = unresolved_md;
    oin.min_scba_bar = min_scba;

    const auto eval = scenario_engine_.evaluate_outcomes(oin);

    TimelineTickFrame frame{};
    frame.tick_index = tick_index_;
    frame.elapsed_s = elapsed_s_;
    frame.simulation_time = scenario_engine_.simulation_time();
    frame.environment_tag = kSimulatedEnvironmentTag;
    frame.world_effects = effects;
    frame.fire_metrics = f_met;
    frame.human_metrics = h_met;
    frame.sensor_stats = s_stat;
    frame.outcome = eval;
    frame.emitted_sensor_frames = emitted;
    frame.newly_triggered_milestones = std::move(newly_trig);

    latest_sensor_frames_ = std::move(emitted);
    latest_tick_ = frame;

    if (elapsed_s_ >= next_checkpoint_s_) {
        record_checkpoint_locked("auto");
        next_checkpoint_s_ += std::max(1.0, config_.auto_checkpoint_interval_s);
    }

    if (config_.stop_on_scenario_outcome &&
        (eval.status == ScenarioExecutionStatus::Succeeded ||
         eval.status == ScenarioExecutionStatus::Failed)) {
        playback_state_ = TimelinePlaybackState::Completed;
    }
    return frame;
}

core::Result<TimelineTickFrame> EmergencyTimelineEngine::run_until(double target_elapsed_s,
                                                                   double step_dt_s) {
    if (!std::isfinite(target_elapsed_s) || target_elapsed_s < 0.0) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid target_elapsed_s");
    }
    std::lock_guard<std::mutex> lk(mutex_);
    if (!active_def_.has_value()) {
        return core::Status::failure(core::ErrorCode::NotInitialized, "Initialize scenario first");
    }
    const double dt = step_dt_s > 0.0 ? step_dt_s : config_.default_step_dt_s;
    TimelineTickFrame last{};
    while (elapsed_s_ + 1e-9 < target_elapsed_s &&
           playback_state_ != TimelinePlaybackState::Completed) {
        const double rem = (target_elapsed_s - elapsed_s_) / config_.time_scale;
        const double step_arg = std::min(dt, std::max(1e-3, rem));
        auto res = step_locked(step_arg);
        if (!res.ok()) {
            return res.status();
        }
        last = std::move(res.value());
    }
    if (latest_tick_.has_value()) {
        return *latest_tick_;
    }
    return last;
}

core::Status EmergencyTimelineEngine::seek_to(double target_elapsed_s, double step_dt_s) {
    if (!std::isfinite(target_elapsed_s) || target_elapsed_s < 0.0) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid seek target");
    }
    std::lock_guard<std::mutex> lk(mutex_);
    if (!active_def_.has_value()) {
        return core::Status::failure(core::ErrorCode::NotInitialized, "Initialize scenario first");
    }

    if (target_elapsed_s + 1e-9 < elapsed_s_) {
        const auto st = reinitialize_from_stored_locked();
        if (!st.ok()) {
            return st;
        }
    }

    const double dt = step_dt_s > 0.0 ? step_dt_s : config_.default_step_dt_s;
    const bool prev_stop = config_.stop_on_scenario_outcome;
    config_.stop_on_scenario_outcome = false;
    while (elapsed_s_ + 1e-9 < target_elapsed_s) {
        const double rem = (target_elapsed_s - elapsed_s_) / config_.time_scale;
        const double step_arg = std::min(dt, std::max(1e-3, rem));
        const auto res = step_locked(step_arg);
        if (!res.ok()) {
            config_.stop_on_scenario_outcome = prev_stop;
            return res.status();
        }
    }
    config_.stop_on_scenario_outcome = prev_stop;
    return core::Status::success();
}

core::Result<std::uint64_t> EmergencyTimelineEngine::inject_runtime_event(
    InjectedEventSpec spec) {
    std::lock_guard<std::mutex> lk(mutex_);
    if (!active_def_.has_value()) {
        return core::Status::failure(core::ErrorCode::NotInitialized, "Initialize scenario first");
    }
    spec.trigger_time_s = elapsed_s_;
    extra_runtime_events_.push_back(spec);
    return event_engine_.inject_now(std::move(spec));
}

core::Result<TimelineCheckpoint> EmergencyTimelineEngine::capture_checkpoint(
    const std::string& label) {
    std::lock_guard<std::mutex> lk(mutex_);
    if (!active_def_.has_value()) {
        return core::Status::failure(core::ErrorCode::NotInitialized, "Initialize scenario first");
    }
    record_checkpoint_locked(label);
    return checkpoints_.back();
}

void EmergencyTimelineEngine::record_checkpoint_locked(const std::string& label) {
    TimelineCheckpoint cp{};
    cp.checkpoint_id = next_checkpoint_id_++;
    cp.label = label;
    cp.tick_index = tick_index_;
    cp.elapsed_s = elapsed_s_;
    cp.environment_tag = kSimulatedEnvironmentTag;
    cp.outcome_status = latest_tick_.has_value()
                            ? latest_tick_->outcome.status
                            : ScenarioExecutionStatus::Running;
    cp.fire_metrics = fire_sim_.metrics();
    cp.human_metrics = human_sim_.metrics();
    checkpoints_.push_back(std::move(cp));
}

void EmergencyTimelineEngine::reset() {
    std::lock_guard<std::mutex> lk(mutex_);
    extra_runtime_events_.clear();
    (void)reinitialize_from_stored_locked();
}

SimulationWorldUpdatePacket EmergencyTimelineEngine::latest_world_packet() const {
    std::lock_guard<std::mutex> lk(mutex_);
    SimulationWorldUpdatePacket pkt{};
    pkt.environment_tag = kSimulatedEnvironmentTag;
    pkt.tick_index = tick_index_;
    pkt.elapsed_s = elapsed_s_;
    pkt.simulation_time = scenario_engine_.simulation_time();
    if (active_def_.has_value()) {
        pkt.scenario_id = active_def_->scenario_id;
        pkt.building_id = active_def_->building.building_id;
    }
    if (active_facility_.has_value()) {
        pkt.facility = *active_facility_;
    }
    pkt.fire_rooms = fire_sim_.rooms();
    pkt.human_agents = human_sim_.agents();
    pkt.sensor_frames = latest_sensor_frames_;
    return pkt;
}

IncidentTimelineTrace EmergencyTimelineEngine::export_trace() const {
    std::lock_guard<std::mutex> lk(mutex_);
    IncidentTimelineTrace tr{};
    tr.version = kSimulationTimelineVersion;
    tr.environment_tag = kSimulatedEnvironmentTag;
    if (active_def_.has_value()) {
        tr.scenario_id = active_def_->scenario_id;
        tr.scenario_name = active_def_->name;
    }
    tr.total_elapsed_s = elapsed_s_;
    tr.total_ticks = tick_index_;
    if (latest_tick_.has_value()) {
        tr.final_status = latest_tick_->outcome.status;
        tr.final_scenario_score = latest_tick_->outcome.scenario_score;
    }
    tr.final_fire_metrics = fire_sim_.metrics();
    tr.final_human_metrics = human_sim_.metrics();
    tr.milestones = milestones_;
    tr.checkpoints = checkpoints_;
    return tr;
}

std::vector<IncidentTimelineMilestoneState> EmergencyTimelineEngine::milestones() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return milestones_;
}

std::vector<TimelineCheckpoint> EmergencyTimelineEngine::checkpoints() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return checkpoints_;
}

std::optional<TimelineTickFrame> EmergencyTimelineEngine::latest_tick() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return latest_tick_;
}

TimelinePlaybackState EmergencyTimelineEngine::playback_state() const noexcept {
    std::lock_guard<std::mutex> lk(mutex_);
    return playback_state_;
}

time::Timestamp EmergencyTimelineEngine::simulation_time() const noexcept {
    return scenario_engine_.simulation_time();
}

double EmergencyTimelineEngine::elapsed_seconds() const noexcept {
    std::lock_guard<std::mutex> lk(mutex_);
    return elapsed_s_;
}

double EmergencyTimelineEngine::time_scale() const noexcept {
    std::lock_guard<std::mutex> lk(mutex_);
    return config_.time_scale;
}

std::uint64_t EmergencyTimelineEngine::tick_count() const noexcept {
    std::lock_guard<std::mutex> lk(mutex_);
    return tick_index_;
}

} // namespace firevision::simulation
