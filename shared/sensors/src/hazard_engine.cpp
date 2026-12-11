#include "firevision/sensors/hazard_engine.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>
#include <utility>

namespace firevision::sensors {

namespace {

double clamp01(double v) noexcept {
    if (!std::isfinite(v)) {
        return 0.0;
    }
    return std::min(1.0, std::max(0.0, v));
}

class FnHazardSink final : public IHazardEngineSink {
public:
    FnHazardSink(std::string name,
                 std::function<core::Status(const BuildingHazardSnapshot&)> cb)
        : name_(std::move(name)), cb_(std::move(cb)) {}

    [[nodiscard]] std::string sink_name() const override { return name_; }
    [[nodiscard]] core::Status on_hazard_updated(
        const BuildingHazardSnapshot& snapshot) override {
        if (cb_) {
            return cb_(snapshot);
        }
        return core::Status::success();
    }

private:
    std::string name_;
    std::function<core::Status(const BuildingHazardSnapshot&)> cb_;
};

} // namespace

// --- ScopedHazardSink ---

ScopedHazardSink::ScopedHazardSink(HazardEngine* engine, std::uint64_t sink_id) noexcept
    : engine_(engine), id_(sink_id) {}

ScopedHazardSink::~ScopedHazardSink() {
    unregister();
}

ScopedHazardSink::ScopedHazardSink(ScopedHazardSink&& other) noexcept
    : engine_(other.engine_), id_(other.id_) {
    other.engine_ = nullptr;
    other.id_ = 0U;
}

ScopedHazardSink& ScopedHazardSink::operator=(ScopedHazardSink&& other) noexcept {
    if (this != &other) {
        unregister();
        engine_ = other.engine_;
        id_ = other.id_;
        other.engine_ = nullptr;
        other.id_ = 0U;
    }
    return *this;
}

bool ScopedHazardSink::is_active() const noexcept {
    return engine_ != nullptr && id_ != 0U;
}

void ScopedHazardSink::unregister() noexcept {
    if (engine_ != nullptr && id_ != 0U) {
        engine_->unregister_sink(id_);
    }
    engine_ = nullptr;
    id_ = 0U;
}

// --- HazardEngine ---

HazardEngine::HazardEngine(HazardEngineConfig config,
                           std::string instance_id,
                           const time::TimeProvider* time_provider)
    : config_(std::move(config)),
      instance_id_(instance_id.empty() ? "hazard-engine" : std::move(instance_id)),
      time_provider_(time_provider != nullptr ? time_provider : &default_time_) {}

HazardEngine::~HazardEngine() = default;

time::Timestamp HazardEngine::current_timestamp() const noexcept {
    if (time_provider_ != nullptr) {
        return time_provider_->steady_clock().now();
    }
    return time::Timestamp(1000ULL, time::ClockDomain::Steady);
}

RoomHazardAssessment HazardEngine::compute_room_locked(
    const RoomHazardInput& in,
    const HazardEngineConfig& cfg,
    const time::Timestamp& now) const noexcept {
    RoomHazardAssessment r;
    r.building_id = in.building_id;
    r.floor_id = in.floor_id;
    r.zone_id = in.zone_id;
    r.room_id = in.room_id;
    r.label = in.label;
    r.assessed_at = now;
    r.confidence = clamp01(in.fusion_confidence);

    const double eff_temp = std::max(in.temperature_k,
                                     in.temperature_k * 0.65 + in.predicted_temperature_k * 0.35);
    const double eff_smoke = std::max(in.smoke_density,
                                      in.smoke_density * 0.65 + in.predicted_smoke_density * 0.35);
    const double eff_flux = std::max(in.heat_flux_kw_m2,
                                     in.heat_flux_kw_m2 * 0.65 + in.predicted_heat_flux_kw_m2 * 0.35);

    // 1. Heat Score
    const double temp_norm =
        clamp01((eff_temp - (cfg.ambient_temperature_k + 8.0)) / 360.0);
    const double flux_norm = clamp01(eff_flux / 20.0);
    r.heat_score = clamp01(std::max({temp_norm, flux_norm, 0.70 * in.fusion_fire_probability}));

    // 2. Smoke Score
    r.smoke_score = clamp01(eff_smoke / 1.5);

    // 3. CO Score (toxic carbon monoxide exposure)
    r.co_score = clamp01((in.co_ppm - 9.0) / 500.0);

    // 4. Visibility (meters + normalized risk score)
    r.visibility_m =
        (eff_smoke > 0.10) ? std::min(30.0, std::max(0.3, 3.0 / eff_smoke)) : 30.0;
    r.visibility_risk_score = clamp01((10.0 - r.visibility_m) / 9.7);

    // 5. Water Risk (separates minor sprinkler spray from active flooding)
    const double flow_risk =
        in.sprinkler_active && in.water_flow_l_per_min <= 100.0
            ? clamp01(in.water_flow_l_per_min / 800.0)
            : clamp01((in.water_flow_l_per_min - 40.0) / 360.0);
    const double depth_risk = clamp01(in.water_depth_m / 0.50);
    r.water_risk = clamp01(std::max(flow_risk, depth_risk));

    // 6. Electrical Risk (water + high power, power fault, UPS thermal/battery depletion)
    const double power_norm = clamp01(in.electrical_power_w / std::max(1000.0, cfg.electrical_high_power_w));
    const double water_pwr_interaction =
        clamp01((0.35 + 0.65 * power_norm) * std::max(r.water_risk, in.sprinkler_active ? 0.35 : 0.0));
    const double fault_component = in.power_faulted ? 0.65 : 0.0;
    const double ups_component = (in.ups_percent < 30.0) ? clamp01((30.0 - in.ups_percent) / 30.0) * 0.55 : 0.0;
    const double heat_arc_component = (r.heat_score > 0.5 && power_norm > 0.3) ? 0.55 * r.heat_score : 0.0;
    r.electrical_risk = clamp01(std::max({water_pwr_interaction, fault_component, ups_component, heat_arc_component}));

    // 7. Explosion Risk (combustible gas / vapor near LEL + ignition energy or pressure blast)
    const double gas_norm =
        clamp01(in.gas_ppm / std::max(100.0, cfg.explosive_gas_lel_ppm));
    const double ignition_driver =
        clamp01(std::max({r.heat_score, r.electrical_risk, in.fusion_fire_probability,
                          in.material_class == FireMaterialClass::HazardousFuel ? 0.55 : 0.15}));
    const double pressure_spike = clamp01(std::abs(in.pressure_delta_pa) / 4000.0);
    r.explosion_risk = clamp01(std::max(
        gas_norm * (0.45 + 0.55 * ignition_driver),
        0.55 * pressure_spike + 0.45 * gas_norm));

    // 8. Collapse Risk (sustained extreme heat, flashover, pressure blast, weakened structures)
    const double thermal_weakening = clamp01((eff_temp - 573.15) / 450.0);
    const double mat_vulnerability =
        (in.material_class == FireMaterialClass::NonCombustible) ? 0.65 : 1.0;
    r.collapse_risk = clamp01(
        mat_vulnerability *
        std::max({in.flashover_risk * 0.85, thermal_weakening * 0.90, pressure_spike * 0.75}));

    // 9. Overall Environmental Hazard Score
    std::array<double, 8> dims = {
        r.heat_score, r.smoke_score, r.co_score, r.visibility_risk_score,
        r.collapse_risk, r.electrical_risk, r.explosion_risk, r.water_risk};
    std::sort(dims.begin(), dims.end(), std::greater<double>());
    const double top_peak = dims[0];
    const double top3_mean = (dims[0] + dims[1] + dims[2]) / 3.0;
    r.hazard_score = clamp01(0.62 * top_peak + 0.38 * top3_mean);

    // 10. Occupancy Risk (present occupants x environmental threat x vulnerability/trapping)
    if (in.occupant_count > 0U || in.vulnerable_occupants > 0U || in.stalled_or_trapped > 0U) {
        const double vuln_boost =
            in.vulnerable_occupants > 0U ? 0.20 : 0.0;
        const double trap_boost =
            in.stalled_or_trapped > 0U ? 0.25 : 0.0;
        const double blocked_boost = in.egress_blocked ? 0.18 : 0.0;
        const double density_factor =
            clamp01(0.60 + 0.40 * std::min(1.0, static_cast<double>(in.occupant_count) / 10.0));
        r.occupancy_risk = clamp01(
            r.hazard_score * density_factor + vuln_boost + trap_boost + blocked_boost);
        if (r.hazard_score < 0.10 && in.stalled_or_trapped == 0U) {
            r.occupancy_risk = std::min(r.occupancy_risk, 0.15);
        }
    } else {
        r.occupancy_risk = 0.0;
    }

    // 11. Firefighter Risk (interior attack threats: flashover, collapse, explosion, elec, zero vis)
    const double severe_interior = std::max({
        r.collapse_risk, r.explosion_risk, in.flashover_risk, r.electrical_risk * 0.85,
        0.55 * r.heat_score + 0.25 * r.visibility_risk_score + 0.20 * r.co_score});
    const double active_ff_boost = (in.firefighter_count > 0U && severe_interior > 0.30) ? 0.08 : 0.0;
    r.firefighter_risk = clamp01(severe_interior + active_ff_boost);

    // 12. Complementary Safety Score
    r.safety_score = clamp01(1.0 - std::max(r.hazard_score, 0.5 * r.occupancy_risk + 0.5 * r.hazard_score));

    // 13. Evacuation Score (urgency for egress clearance)
    double arrival_urgency = 0.0;
    if (in.fire_arrival_time_s.has_value()) {
        const double arr = std::max(0.0, *in.fire_arrival_time_s);
        arrival_urgency = clamp01(1.0 - (arr / 180.0)); // Escalates if impact within 3m
    }
    const double base_evac =
        std::max({r.hazard_score, r.occupancy_risk, 0.70 * arrival_urgency});
    const double people_mult =
        (in.occupant_count > 0U || in.vulnerable_occupants > 0U || in.stalled_or_trapped > 0U)
            ? 1.0
            : 0.75;
    r.evacuation_score = clamp01(
        base_evac * people_mult + (in.egress_blocked && r.hazard_score > 0.25 ? 0.15 : 0.0));

    // Tenability & Severity classification
    r.tenable = (in.temperature_k <= cfg.tenability_max_temp_k) &&
                (in.smoke_density <= cfg.tenability_max_smoke) &&
                (in.co_ppm <= cfg.tenability_max_co_ppm) &&
                (r.visibility_m >= cfg.min_tenable_visibility_m || in.smoke_density < 0.05) &&
                (r.explosion_risk < 0.60) && (r.collapse_risk < 0.60);

    if (!r.tenable && r.hazard_score >= 0.88) {
        r.severity = RoomHazardSeverity::Unsurvivable;
    } else if (r.hazard_score >= cfg.critical_hazard_threshold || !r.tenable) {
        r.severity = RoomHazardSeverity::Critical;
    } else if (r.hazard_score >= cfg.severe_hazard_threshold) {
        r.severity = RoomHazardSeverity::Severe;
    } else if (r.hazard_score >= 0.30) {
        r.severity = RoomHazardSeverity::Warning;
    } else if (r.hazard_score >= 0.12) {
        r.severity = RoomHazardSeverity::Advisory;
    } else {
        r.severity = RoomHazardSeverity::Safe;
    }

    // Dominant threat tag
    struct ThreatPair {
        const char* name;
        double score;
    };
    const std::array<ThreatPair, 8> threats = {{
        {"Heat", r.heat_score},
        {"Smoke", r.smoke_score},
        {"CO", r.co_score},
        {"LowVisibility", r.visibility_risk_score},
        {"Collapse", r.collapse_risk},
        {"Electrical", r.electrical_risk},
        {"Explosion", r.explosion_risk},
        {"Water", r.water_risk},
    }};
    const auto best_it = std::max_element(
        threats.begin(), threats.end(),
        [](const ThreatPair& a, const ThreatPair& b) { return a.score < b.score; });
    r.dominant_threat = (best_it->score >= 0.10) ? best_it->name : "None";

    std::ostringstream oss;
    oss << std::fixed;
    oss.precision(2);
    oss << "Room " << in.room_id.value() << " [" << to_string(r.severity)
        << "] haz=" << r.hazard_score << " safe=" << r.safety_score
        << " evac=" << r.evacuation_score << " vis=" << r.visibility_m << "m"
        << " dom=" << r.dominant_threat;
    r.summary = oss.str();

    rooms_assessed_.fetch_add(1U, std::memory_order_relaxed);
    return r;
}

RoomHazardAssessment HazardEngine::assess_room(
    const RoomHazardInput& input,
    const time::Timestamp& now) const {
    const HazardEngineConfig cfg = config();
    const time::Timestamp t =
        now.nanoseconds() > 0U ? now : current_timestamp();
    return compute_room_locked(input, cfg, t);
}

core::Result<BuildingHazardSnapshot> HazardEngine::evaluate_building(
    domain::ids::BuildingId building_id,
    const std::vector<RoomHazardInput>& rooms,
    const time::Timestamp& now) {
    const HazardEngineConfig cfg = config();
    if (rooms.size() > cfg.max_rooms) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Room count exceeds HazardEngine max_rooms bound");
    }

    const time::Timestamp t0 = current_timestamp();
    const time::Timestamp ts = now.nanoseconds() > 0U ? now : t0;

    BuildingHazardSnapshot snap;
    snap.building_id = building_id;
    snap.assessed_at = ts;
    snap.snapshot_sequence = next_seq_.fetch_add(1U, std::memory_order_relaxed);
    snap.room_assessments.reserve(rooms.size());

    for (const auto& rm_in : rooms) {
        RoomHazardAssessment ra = compute_room_locked(rm_in, cfg, ts);
        if (ra.hazard_score >= snap.max_hazard_score) {
            snap.max_hazard_score = ra.hazard_score;
            snap.highest_hazard_room_id = ra.room_id;
        }
        if (ra.evacuation_score >= snap.max_evacuation_score) {
            snap.max_evacuation_score = ra.evacuation_score;
            snap.highest_evacuation_room_id = ra.room_id;
        }
        snap.min_safety_score = std::min(snap.min_safety_score, ra.safety_score);
        if (ra.severity >= RoomHazardSeverity::Warning) {
            ++snap.unsafe_room_count;
        }
        if (ra.severity >= RoomHazardSeverity::Critical) {
            ++snap.critical_room_count;
        }
        snap.room_assessments.push_back(std::move(ra));
    }

    std::ostringstream oss;
    oss << std::fixed;
    oss.precision(2);
    oss << "Building " << building_id.value() << ": rooms=" << snap.room_assessments.size()
        << " unsafe=" << snap.unsafe_room_count
        << " critical=" << snap.critical_room_count
        << " maxHaz=" << snap.max_hazard_score
        << " minSafe=" << snap.min_safety_score;
    snap.summary = oss.str();

    {
        std::lock_guard<std::mutex> lock(mutex_);
        latest_snapshot_ = snap;
    }

    const time::Timestamp t1 = current_timestamp();
    const std::uint64_t lat =
        (t1.nanoseconds() >= t0.nanoseconds()) ? (t1.nanoseconds() - t0.nanoseconds()) : 0U;
    record_latency(lat, snap.room_assessments.size(), snap.critical_room_count);
    notify_sinks(snap);
    return snap;
}

std::optional<BuildingHazardSnapshot> HazardEngine::latest_snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return latest_snapshot_;
}

std::vector<RoomHazardAssessment> HazardEngine::unsafe_rooms() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<RoomHazardAssessment> out;
    if (!latest_snapshot_.has_value()) {
        return out;
    }
    for (const auto& r : latest_snapshot_->room_assessments) {
        if (r.severity >= RoomHazardSeverity::Warning) {
            out.push_back(r);
        }
    }
    return out;
}

std::vector<RoomHazardAssessment> HazardEngine::top_evacuation_priorities(
    std::size_t limit) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<RoomHazardAssessment> out;
    if (!latest_snapshot_.has_value() || limit == 0U) {
        return out;
    }
    out = latest_snapshot_->room_assessments;
    std::sort(out.begin(), out.end(),
              [](const RoomHazardAssessment& a, const RoomHazardAssessment& b) {
                  return a.evacuation_score > b.evacuation_score;
              });
    if (out.size() > limit) {
        out.resize(limit);
    }
    return out;
}

std::uint64_t HazardEngine::register_sink(IHazardEngineSink* sink) {
    if (sink == nullptr) {
        return 0U;
    }
    const std::uint64_t sid = next_sink_id_.fetch_add(1U, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.push_back(SinkEntry{sid, sink, nullptr, true});
    return sid;
}

ScopedHazardSink HazardEngine::register_sink_scoped(IHazardEngineSink* sink) {
    return ScopedHazardSink(this, register_sink(sink));
}

ScopedHazardSink HazardEngine::register_sink_fn(
    std::string name,
    std::function<core::Status(const BuildingHazardSnapshot&)> callback) {
    if (!callback) {
        return ScopedHazardSink{};
    }
    auto owned = std::make_shared<FnHazardSink>(std::move(name), std::move(callback));
    const std::uint64_t sid = next_sink_id_.fetch_add(1U, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.push_back(SinkEntry{sid, nullptr, std::move(owned), true});
    return ScopedHazardSink(this, sid);
}

void HazardEngine::unregister_sink(std::uint64_t sink_id) noexcept {
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.erase(std::remove_if(sinks_.begin(), sinks_.end(),
                                [sink_id](const SinkEntry& e) { return e.id == sink_id; }),
                 sinks_.end());
}

void HazardEngine::set_config(HazardEngineConfig config) {
    std::lock_guard<std::mutex> lock(mutex_);
    config_ = std::move(config);
}

HazardEngineConfig HazardEngine::config() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return config_;
}

HazardEngineMetrics HazardEngine::metrics() const noexcept {
    HazardEngineMetrics m;
    m.rooms_assessed = rooms_assessed_.load(std::memory_order_relaxed);
    m.snapshots_computed = snapshots_computed_.load(std::memory_order_relaxed);
    m.critical_rooms_flagged = critical_rooms_flagged_.load(std::memory_order_relaxed);
    m.sinks_notified = sinks_notified_.load(std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(latency_mutex_);
        m.min_latency_ns = min_latency_ns_;
        m.max_latency_ns = max_latency_ns_;
        m.total_latency_ns = total_latency_ns_;
    }
    return m;
}

void HazardEngine::notify_sinks(const BuildingHazardSnapshot& snapshot) {
    std::vector<SinkEntry> snap;
    {
        std::lock_guard<std::mutex> lock(sink_mutex_);
        snap = sinks_;
    }
    for (const auto& e : snap) {
        if (!e.active) {
            continue;
        }
        IHazardEngineSink* target = e.owned_sink ? e.owned_sink.get() : e.external_sink;
        if (target != nullptr) {
            (void)target->on_hazard_updated(snapshot);
            sinks_notified_.fetch_add(1U, std::memory_order_relaxed);
        }
    }
}

void HazardEngine::record_latency(std::uint64_t ns,
                                  std::size_t rooms,
                                  std::size_t crit) const noexcept {
    (void)rooms;
    snapshots_computed_.fetch_add(1U, std::memory_order_relaxed);
    critical_rooms_flagged_.fetch_add(static_cast<std::uint64_t>(crit),
                                      std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(latency_mutex_);
    if (min_latency_ns_ == 0U || ns < min_latency_ns_) {
        min_latency_ns_ = ns;
    }
    if (ns > max_latency_ns_) {
        max_latency_ns_ = ns;
    }
    total_latency_ns_ += ns;
}

} // namespace firevision::sensors
