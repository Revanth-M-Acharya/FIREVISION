#include "firevision/sensors/fire_prediction_engine.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <sstream>
#include <utility>

namespace firevision::sensors {

namespace {

double clamp_d(double v, double lo, double hi) noexcept {
    if (!std::isfinite(v)) {
        return lo;
    }
    return std::min(hi, std::max(lo, v));
}

class FnFirePredictionSink final : public IFirePredictionSink {
public:
    FnFirePredictionSink(std::string name,
                         std::function<core::Status(const FirePredictionResult&)> cb)
        : name_(std::move(name)), cb_(std::move(cb)) {}

    [[nodiscard]] std::string sink_name() const override { return name_; }
    [[nodiscard]] core::Status on_fire_prediction_updated(
        const FirePredictionResult& result) override {
        if (cb_) {
            return cb_(result);
        }
        return core::Status::success();
    }

private:
    std::string name_;
    std::function<core::Status(const FirePredictionResult&)> cb_;
};

struct RoomSimState {
    CompartmentFireInput cfg{};
    MaterialCombustionProfile mat{};
    double volume_m3{75.0};
    double thermal_cap_kj_per_k{90.0};
    double temp_k{293.15};
    double smoke{0.0};
    double heat_flux{0.0};
    double co_ppm{0.0};
    double remaining_fuel_mj{10000.0};
    double fire_intensity{0.0};
    double burning_seconds{0.0};
    double vent_factor{0.4};
    double exterior_vent_loss{0.0};
    double hvac_airflow_m3_per_s{0.0};
    bool hvac_smoke_active{false};
    bool pressurized{false};
    std::optional<double> arrival_time_s{};
};

} // namespace

// --- ScopedFirePredictionSink ---

ScopedFirePredictionSink::ScopedFirePredictionSink(FireBehaviourPredictor* predictor,
                                                   std::uint64_t sink_id) noexcept
    : predictor_(predictor), id_(sink_id) {}

ScopedFirePredictionSink::~ScopedFirePredictionSink() {
    unregister();
}

ScopedFirePredictionSink::ScopedFirePredictionSink(ScopedFirePredictionSink&& other) noexcept
    : predictor_(other.predictor_), id_(other.id_) {
    other.predictor_ = nullptr;
    other.id_ = 0U;
}

ScopedFirePredictionSink& ScopedFirePredictionSink::operator=(
    ScopedFirePredictionSink&& other) noexcept {
    if (this != &other) {
        unregister();
        predictor_ = other.predictor_;
        id_ = other.id_;
        other.predictor_ = nullptr;
        other.id_ = 0U;
    }
    return *this;
}

bool ScopedFirePredictionSink::is_active() const noexcept {
    return predictor_ != nullptr && id_ != 0U;
}

void ScopedFirePredictionSink::unregister() noexcept {
    if (predictor_ != nullptr && id_ != 0U) {
        predictor_->unregister_sink(id_);
    }
    predictor_ = nullptr;
    id_ = 0U;
}

// --- FireBehaviourPredictor ---

FireBehaviourPredictor::FireBehaviourPredictor(FirePredictionConfig config,
                                               std::string instance_id,
                                               const time::TimeProvider* time_provider)
    : config_(std::move(config)),
      instance_id_(instance_id.empty() ? "fire-behaviour-predictor" : std::move(instance_id)),
      time_provider_(time_provider != nullptr ? time_provider : &default_time_) {
    if (config_.dt_seconds <= 0.05 || config_.dt_seconds > 5.0) {
        config_.dt_seconds = 1.0;
    }
}

FireBehaviourPredictor::~FireBehaviourPredictor() = default;

time::Timestamp FireBehaviourPredictor::current_timestamp() const noexcept {
    if (time_provider_ != nullptr) {
        return time_provider_->steady_clock().now();
    }
    return time::Timestamp(1000ULL, time::ClockDomain::Steady);
}

core::Result<FirePredictionResult> FireBehaviourPredictor::predict(
    const FirePredictionInput& input) const {
    const FirePredictionConfig cfg = config();
    if (input.compartments.empty()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "FirePredictionInput contains no compartments");
    }
    if (input.compartments.size() > cfg.max_compartments ||
        input.openings.size() > cfg.max_openings) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "FirePredictionInput exceeds compartment or opening bounds");
    }

    const time::Timestamp t0 = current_timestamp();

    std::vector<RoomSimState> rooms;
    rooms.reserve(input.compartments.size());
    std::map<domain::ids::RoomId, std::size_t> id_to_idx;

    double ambient_sum = 0.0;
    for (std::size_t i = 0U; i < input.compartments.size(); ++i) {
        const auto& c = input.compartments[i];
        if (!c.room_id.is_valid()) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "CompartmentFireInput has invalid RoomId");
        }
        if (id_to_idx.find(c.room_id) != id_to_idx.end()) {
            return core::Status::failure(core::ErrorCode::AlreadyExists,
                                         "Duplicate RoomId in FirePredictionInput");
        }
        RoomSimState st;
        st.cfg = c;
        st.mat = default_material_profile(c.material_class);
        const double area = std::max(2.0, c.floor_area_sqm);
        const double height = std::max(2.0, c.ceiling_height_m);
        st.volume_m3 = area * height;
        // Air + effective wall thermal mass capacitance (kJ/K):
        // ~1.2 kg/m3 * 1.005 kJ/(kg*K) * V * boundary thermal factor (3.8)
        st.thermal_cap_kj_per_k = std::max(20.0, 1.2 * 1.005 * st.volume_m3 * 3.8);
        st.temp_k = std::max(250.0, c.initial_temperature_k);
        st.smoke = std::max(0.0, c.initial_smoke_density);
        st.heat_flux = std::max(0.0, c.initial_heat_flux_kw_m2);
        st.co_ppm = std::max(0.0, c.initial_co_ppm);
        st.remaining_fuel_mj = st.mat.fuel_load_mj_per_m2 * area;
        st.pressurized = c.pressurized;
        ambient_sum += c.ambient_temperature_k;

        const bool seed_burning =
            (c.initial_fire_probability >= 0.45) ||
            (st.temp_k >= cfg.affected_temp_threshold_k) ||
            (c.initial_heat_flux_kw_m2 >= 5.0);
        if (seed_burning) {
            const double t_excess = std::max(0.0, st.temp_k - c.ambient_temperature_k) / 250.0;
            st.fire_intensity = clamp_d(std::max(c.initial_fire_probability, t_excess), 0.15, 1.0);
            st.burning_seconds = 15.0 + 45.0 * st.fire_intensity;
            st.arrival_time_s = 0.0;
        } else if (st.smoke >= cfg.affected_smoke_threshold) {
            st.arrival_time_s = 0.0;
        }

        id_to_idx[c.room_id] = i;
        rooms.push_back(std::move(st));
    }

    // Apply HVAC unit state per room/zone/floor
    for (const auto& hvac : input.hvac_units) {
        for (auto& r : rooms) {
            const bool room_match =
                (hvac.room_id.is_valid() && hvac.room_id == r.cfg.room_id) ||
                (!hvac.room_id.is_valid() && hvac.zone_id.is_valid() &&
                 hvac.zone_id == r.cfg.zone_id) ||
                (!hvac.room_id.is_valid() && !hvac.zone_id.is_valid() &&
                 hvac.floor_id.is_valid() && hvac.floor_id == r.cfg.floor_id);
            if (!room_match) {
                continue;
            }
            if (hvac.pressurized_stairwell && r.cfg.refuge_or_stair) {
                r.pressurized = true;
            }
            if (!hvac.smoke_damper_closed && hvac.airflow_m3_per_h > 0.0) {
                r.hvac_smoke_active = true;
                r.hvac_airflow_m3_per_s += (hvac.airflow_m3_per_h / 3600.0);
            }
        }
    }

    struct EdgeLink {
        std::size_t a{0U};
        std::size_t b{0U};
        OpeningVentilationInput spec{};
        double thermal_exposure_s{0.0};
    };
    std::vector<EdgeLink> links;
    links.reserve(input.openings.size());

    for (const auto& op : input.openings) {
        const auto it_a = id_to_idx.find(op.from_room_id);
        if (it_a == id_to_idx.end()) {
            continue;
        }
        auto& ra = rooms[it_a->second];
        const double w = std::max(0.2, op.width_m);
        const double h = std::max(0.4, op.height_m);
        const double area_sqrt_h = (w * h) * std::sqrt(h);

        if (op.is_exterior || !op.to_room_id.is_valid()) {
            if (op.is_open || op.breached) {
                // Exterior open/broken window supplies oxygen (boosts fire HRR) while venting heat/smoke.
                ra.vent_factor = clamp_d(ra.vent_factor + 0.30 * area_sqrt_h, 0.25, 1.85);
                ra.exterior_vent_loss += 0.005 * area_sqrt_h;
            }
            continue;
        }

        const auto it_b = id_to_idx.find(op.to_room_id);
        if (it_b == id_to_idx.end() || it_a->second == it_b->second) {
            continue;
        }
        if (op.is_open || op.breached) {
            ra.vent_factor = clamp_d(ra.vent_factor + 0.12 * area_sqrt_h, 0.25, 1.85);
            rooms[it_b->second].vent_factor =
                clamp_d(rooms[it_b->second].vent_factor + 0.12 * area_sqrt_h, 0.25, 1.85);
        }
        links.push_back(EdgeLink{it_a->second, it_b->second, op, 0.0});
    }

    const std::array<PredictionHorizon, kPredictionHorizonCount> kHorizons = {
        PredictionHorizon::TenSeconds,
        PredictionHorizon::ThirtySeconds,
        PredictionHorizon::OneMinute,
        PredictionHorizon::FiveMinutes,
    };

    FirePredictionResult result;
    result.building_id = input.building_id;
    result.prediction_sequence = next_seq_.fetch_add(1U, std::memory_order_relaxed);
    result.predicted_at =
        input.predicted_at.nanoseconds() > 0U ? input.predicted_at : t0;
    result.ambient_temperature_k =
        ambient_sum / static_cast<double>(input.compartments.size());
    result.horizons.reserve(kHorizons.size());

    auto capture_horizon = [&](PredictionHorizon ph, double sim_t) {
        HorizonSpreadPrediction hp;
        hp.horizon = ph;
        hp.horizon_s = sim_t;
        hp.room_predictions.reserve(rooms.size());

        std::map<domain::ids::ZoneId, RiskZoneForecast> risk_by_zone;
        std::map<domain::ids::ZoneId, SafeZoneForecast> safe_by_zone;
        std::map<domain::ids::ZoneId, bool> zone_has_risk;

        for (const auto& r : rooms) {
            RoomFirePrediction rp;
            rp.room_id = r.cfg.room_id;
            rp.floor_id = r.cfg.floor_id;
            rp.zone_id = r.cfg.zone_id;
            rp.label = r.cfg.label;
            rp.predicted_temperature_k = r.temp_k;
            rp.temperature_growth_k = r.temp_k - r.cfg.initial_temperature_k;
            rp.predicted_smoke_density = r.smoke;
            rp.smoke_growth = r.smoke - r.cfg.initial_smoke_density;
            rp.predicted_heat_flux_kw_m2 = r.heat_flux;
            rp.predicted_co_ppm = r.co_ppm;
            rp.predicted_visibility_m =
                (r.smoke > 0.05) ? clamp_d(3.0 / r.smoke, 0.3, 30.0) : 30.0;
            const double t_norm =
                clamp_d((r.temp_k - 310.0) / std::max(50.0, r.mat.ignition_temp_k - 310.0),
                        0.0, 1.0);
            rp.ignition_probability =
                clamp_d(std::max(r.fire_intensity, 0.70 * t_norm + 0.30 * clamp_d(r.smoke / 1.5, 0.0, 1.0)),
                        0.0, 1.0);
            rp.flashover_risk = clamp_d(
                (r.temp_k - 473.15) / std::max(100.0, r.mat.flashover_temp_k - 473.15), 0.0, 1.0);
            rp.arrival_time_s = r.arrival_time_s;
            rp.affected =
                (r.temp_k >= cfg.affected_temp_threshold_k) ||
                (r.smoke >= cfg.affected_smoke_threshold) ||
                (rp.ignition_probability >= cfg.affected_ignition_threshold);
            rp.safe_for_occupancy =
                (!rp.affected) && (r.temp_k <= cfg.safe_max_temp_k) &&
                (r.smoke <= cfg.safe_max_smoke_density) && (r.co_ppm <= 35.0);

            if (r.fire_intensity >= 0.40 || r.temp_k >= r.mat.ignition_temp_k) {
                rp.zone_kind = RoomPredictionZoneKind::ActiveFireCore;
            } else if (r.temp_k >= cfg.affected_temp_threshold_k) {
                rp.zone_kind = RoomPredictionZoneKind::ThermalHazardZone;
            } else if (r.smoke >= cfg.affected_smoke_threshold) {
                rp.zone_kind = RoomPredictionZoneKind::SmokeHazardZone;
            } else if (!rp.safe_for_occupancy) {
                rp.zone_kind = RoomPredictionZoneKind::PreHazardWatch;
            } else if (r.cfg.refuge_or_stair || r.pressurized) {
                rp.zone_kind = RoomPredictionZoneKind::RefugeProtected;
            } else {
                rp.zone_kind = RoomPredictionZoneKind::SafeZone;
            }

            if (rp.affected) {
                ++hp.affected_rooms;
                hp.affected_room_ids.push_back(rp.room_id);
                hp.total_affected_area_sqm += std::max(2.0, r.cfg.floor_area_sqm);
            }
            hp.max_temperature_k = std::max(hp.max_temperature_k, rp.predicted_temperature_k);
            hp.max_smoke_density = std::max(hp.max_smoke_density, rp.predicted_smoke_density);
            hp.max_heat_flux_kw_m2 =
                std::max(hp.max_heat_flux_kw_m2, rp.predicted_heat_flux_kw_m2);

            const domain::ids::ZoneId zkey =
                rp.zone_id.is_valid() ? rp.zone_id : domain::ids::ZoneId(rp.room_id.value());
            if (!rp.safe_for_occupancy) {
                zone_has_risk[zkey] = true;
                auto& rz = risk_by_zone[zkey];
                rz.zone_id = zkey;
                rz.floor_id = rp.floor_id;
                if (!rz.room_id.is_valid() || rp.predicted_temperature_k >= rz.peak_temperature_k) {
                    rz.room_id = rp.room_id;
                }
                rz.peak_temperature_k = std::max(rz.peak_temperature_k, rp.predicted_temperature_k);
                rz.peak_smoke_density = std::max(rz.peak_smoke_density, rp.predicted_smoke_density);
                const double rscore = clamp_d(
                    std::max({rp.ignition_probability,
                              clamp_d(rp.predicted_smoke_density / 1.5, 0.0, 1.0),
                              rp.flashover_risk}),
                    0.0, 1.0);
                rz.risk_score = std::max(rz.risk_score, rscore);
                if (rp.arrival_time_s.has_value()) {
                    if (!rz.earliest_arrival_s.has_value() ||
                        *rp.arrival_time_s < *rz.earliest_arrival_s) {
                        rz.earliest_arrival_s = rp.arrival_time_s;
                    }
                }
                if (rz.reason.empty()) {
                    rz.reason = (rp.zone_kind == RoomPredictionZoneKind::ActiveFireCore)
                                    ? "Active combustion core"
                                    : (rp.zone_kind == RoomPredictionZoneKind::ThermalHazardZone
                                           ? "High thermal flux/temperature growth"
                                           : "Elevated smoke/CO ingress");
                }
            } else {
                auto& sz = safe_by_zone[zkey];
                if (!sz.room_id.is_valid()) {
                    sz.zone_id = zkey;
                    sz.floor_id = rp.floor_id;
                    sz.room_id = rp.room_id;
                    sz.max_temperature_k = rp.predicted_temperature_k;
                    sz.max_smoke_density = rp.predicted_smoke_density;
                    sz.min_visibility_m = rp.predicted_visibility_m;
                } else {
                    sz.max_temperature_k = std::max(sz.max_temperature_k, rp.predicted_temperature_k);
                    sz.max_smoke_density = std::max(sz.max_smoke_density, rp.predicted_smoke_density);
                    sz.min_visibility_m = std::min(sz.min_visibility_m, rp.predicted_visibility_m);
                }
                const double t_margin = clamp_d(
                    (cfg.safe_max_temp_k - sz.max_temperature_k) /
                        std::max(1.0, cfg.safe_max_temp_k - r.cfg.ambient_temperature_k),
                    0.0, 1.0);
                const double s_margin = clamp_d(
                    (cfg.safe_max_smoke_density - sz.max_smoke_density) /
                        std::max(0.01, cfg.safe_max_smoke_density),
                    0.0, 1.0);
                sz.safety_margin = std::min(t_margin, s_margin);
                sz.reason = r.pressurized
                                ? "Pressurized safe compartment below hazard thresholds"
                                : "Ambient temperature and smoke below tenability threshold";
            }

            hp.room_predictions.push_back(std::move(rp));
        }

        for (const auto& kv : risk_by_zone) {
            hp.risk_zones.push_back(kv.second);
        }
        for (const auto& kv : safe_by_zone) {
            if (!zone_has_risk[kv.first]) {
                hp.safe_zones.push_back(kv.second);
            }
        }
        if (sim_t > 0.0 && hp.total_affected_area_sqm > 0.0) {
            // Equivalent circular fire front radius sqrt(A / pi) / t
            const double eq_radius = std::sqrt(hp.total_affected_area_sqm / 3.141592653589793);
            hp.estimated_spread_velocity_m_per_s = eq_radius / sim_t;
        }
        std::ostringstream oss;
        oss << std::fixed;
        oss.precision(1);
        oss << to_string(ph) << ": affected=" << hp.affected_rooms
            << "/" << rooms.size() << " maxT=" << hp.max_temperature_k
            << "K maxSmoke=" << hp.max_smoke_density << "/m"
            << " riskZones=" << hp.risk_zones.size()
            << " safeZones=" << hp.safe_zones.size();
        hp.summary = oss.str();
        return hp;
    };

    const double dt = cfg.dt_seconds;
    const double max_horizon_s = horizon_seconds(PredictionHorizon::FiveMinutes);
    const std::size_t total_steps =
        static_cast<std::size_t>(std::ceil(max_horizon_s / dt));
    std::size_t next_h_idx = 0U;

    const std::size_t n_rooms = rooms.size();
    std::vector<double> d_temp(n_rooms, 0.0);
    std::vector<double> d_smoke(n_rooms, 0.0);
    std::vector<double> d_co(n_rooms, 0.0);

    for (std::size_t step = 1U; step <= total_steps; ++step) {
        const double sim_t = static_cast<double>(step) * dt;
        std::fill(d_temp.begin(), d_temp.end(), 0.0);
        std::fill(d_smoke.begin(), d_smoke.end(), 0.0);
        std::fill(d_co.begin(), d_co.end(), 0.0);

        // 1. Intra-compartment combustion heat release, smoke/CO generation & exterior cooling
        for (std::size_t i = 0U; i < n_rooms; ++i) {
            auto& r = rooms[i];
            const bool ignited =
                (r.fire_intensity > 0.05) || (r.temp_k >= r.mat.ignition_temp_k);
            if (ignited && r.remaining_fuel_mj > 0.0) {
                r.burning_seconds += dt * r.mat.flame_spread_multiplier;
                const double t2_q_kw =
                    r.mat.growth_alpha_kw_per_s2 * r.burning_seconds * r.burning_seconds;
                const double max_q_kw =
                    r.mat.peak_hrr_kw_per_m2 * std::max(2.0, r.cfg.floor_area_sqm) * r.vent_factor;
                const double established_floor_kw =
                    4.5 * std::max(4.0, r.cfg.floor_area_sqm) * r.fire_intensity;
                double q_kw = std::min(max_q_kw, std::max(t2_q_kw, established_floor_kw));
                if (r.cfg.sprinkler_active) {
                    q_kw *= cfg.sprinkler_hrr_damping;
                }
                const double consumed_mj = (q_kw * dt) / 1000.0;
                const double actual_mj = std::min(r.remaining_fuel_mj, consumed_mj);
                r.remaining_fuel_mj -= actual_mj;
                const double actual_q_kw = (actual_mj * 1000.0) / dt;

                r.fire_intensity = clamp_d(actual_q_kw / std::max(1.0, max_q_kw), 0.10, 1.0);
                // Convective fraction ~0.70 enters upper gas layer
                const double dq_kj = 0.70 * actual_q_kw * dt;
                d_temp[i] += dq_kj / r.thermal_cap_kj_per_k;

                // Radiative / convective incident heat flux (kW/m^2)
                r.heat_flux = clamp_d(
                    (actual_q_kw / std::max(4.0, r.cfg.floor_area_sqm)) * 0.14, 0.0, 200.0);

                // Smoke extinction density growth (1/m per second) & CO (ppm)
                const double smoke_prod =
                    (actual_q_kw / std::max(20.0, r.volume_m3)) * r.mat.soot_yield * 0.16;
                const double co_prod =
                    (actual_q_kw / std::max(20.0, r.volume_m3)) * r.mat.co_yield_factor * 4.5;
                d_smoke[i] += smoke_prod * dt;
                d_co[i] += co_prod * dt;
            }

            // Boundary heat loss & exterior window smoke/heat venting
            const double excess_t = std::max(0.0, r.temp_k - r.cfg.ambient_temperature_k);
            const double wall_loss_k_per_s = 0.0014 * excess_t;
            const double ext_temp_loss = r.exterior_vent_loss * 0.18 * excess_t;
            d_temp[i] -= (wall_loss_k_per_s + ext_temp_loss) * dt;
            d_smoke[i] -= (0.002 + r.exterior_vent_loss * 0.45) * r.smoke * dt;
            d_co[i] -= (0.001 + r.exterior_vent_loss * 0.45) * r.co_ppm * dt;
        }

        // 2. Inter-compartment door, corridor, stair & barrier transfer
        for (auto& edge : links) {
            const auto& ra = rooms[edge.a];
            const auto& rb = rooms[edge.b];

            const double t_diff = ra.temp_k - rb.temp_k;
            const std::size_t hot = (t_diff >= 0.0) ? edge.a : edge.b;
            const std::size_t cold = (t_diff >= 0.0) ? edge.b : edge.a;
            const double hot_excess =
                std::max(0.0, rooms[hot].temp_k - rooms[hot].cfg.ambient_temperature_k);

            if (edge.spec.fire_rated && !edge.spec.is_open && !edge.spec.breached &&
                hot_excess > 60.0) {
                edge.thermal_exposure_s += dt * (hot_excess / 180.0);
            }
            const bool barrier_failed =
                edge.spec.is_open || edge.spec.breached ||
                (edge.spec.fire_rated && edge.thermal_exposure_s >= cfg.fire_door_resistance_s);

            double cond = 0.0;
            if (barrier_failed) {
                const double area =
                    std::max(0.2, edge.spec.width_m) * std::max(0.8, edge.spec.height_m);
                const double dist = std::max(1.0, edge.spec.distance_m);
                cond = clamp_d(0.014 * (area / dist), 0.003, 0.045);
                if (edge.spec.is_corridor_link && !edge.spec.is_door) {
                    cond *= 1.15;
                }
            } else if (edge.spec.fire_rated) {
                cond = 0.00015; // Fire-rated closed barrier strongly isolates heat & blocks smoke
            } else {
                cond = 0.0022;  // Standard non-rated closed door leaks gently around gaps
            }

            // Stack effect buoyancy accelerates upward floor-to-floor spread in open/non-rated stairs
            double smoke_dir_mult = 1.0;
            if (edge.spec.is_stair_vertical) {
                if (rooms[cold].cfg.floor_id.value() > rooms[hot].cfg.floor_id.value()) {
                    cond *= cfg.stack_effect_buoyancy_gain;
                    smoke_dir_mult = cfg.stack_effect_buoyancy_gain;
                }
            }

            if (rooms[cold].pressurized) {
                cond *= 0.05;
                smoke_dir_mult *= 0.05;
            }

            // Bidirectional enthalpy transfer weighted by thermal mass
            const double flow_t = cond * t_diff;
            const double cap_ratio_ab =
                rooms[edge.a].thermal_cap_kj_per_k /
                std::max(1.0, rooms[edge.b].thermal_cap_kj_per_k);
            d_temp[edge.a] -= flow_t * dt * 0.35;
            d_temp[edge.b] += flow_t * dt * clamp_d(cap_ratio_ab, 0.25, 2.0);

            const double s_diff = ra.smoke - rb.smoke;
            const double s_flow = cond * 1.45 * smoke_dir_mult * s_diff;
            d_smoke[edge.a] -= s_flow * dt * 0.25;
            d_smoke[edge.b] += s_flow * dt;

            const double co_diff = ra.co_ppm - rb.co_ppm;
            const double co_flow = cond * 1.35 * smoke_dir_mult * co_diff;
            d_co[edge.a] -= co_flow * dt * 0.25;
            d_co[edge.b] += co_flow * dt;
        }

        // 3. Shared HVAC duct smoke propagation (only when HVAC active & smoke dampers open)
        std::map<domain::ids::ZoneId, double> zone_smoke_src;
        std::map<domain::ids::ZoneId, std::size_t> zone_active_cnt;
        for (const auto& r : rooms) {
            if (r.hvac_smoke_active && r.cfg.zone_id.is_valid()) {
                zone_smoke_src[r.cfg.zone_id] += r.smoke;
                zone_active_cnt[r.cfg.zone_id] += 1U;
            }
        }
        for (std::size_t i = 0U; i < n_rooms; ++i) {
            auto& r = rooms[i];
            if (r.hvac_smoke_active && !r.pressurized && r.cfg.zone_id.is_valid()) {
                const auto cnt = zone_active_cnt[r.cfg.zone_id];
                if (cnt > 1U) {
                    const double mean_s =
                        zone_smoke_src[r.cfg.zone_id] / static_cast<double>(cnt);
                    const double exchange =
                        clamp_d((r.hvac_airflow_m3_per_s / std::max(10.0, r.volume_m3)) *
                                    cfg.hvac_coupling_gain,
                                0.0, 0.05);
                    d_smoke[i] += exchange * (mean_s - r.smoke) * dt;
                }
            }
        }

        // 4. Advance states & detect arrival / secondary ignition
        for (std::size_t i = 0U; i < n_rooms; ++i) {
            auto& r = rooms[i];
            r.temp_k = clamp_d(r.temp_k + d_temp[i], r.cfg.ambient_temperature_k - 5.0, 1350.0);
            r.smoke = clamp_d(r.smoke + d_smoke[i], 0.0, 20.0);
            r.co_ppm = clamp_d(r.co_ppm + d_co[i], 0.0, 10000.0);
            if (r.fire_intensity <= 0.05 && r.temp_k >= r.mat.ignition_temp_k &&
                r.remaining_fuel_mj > 0.0) {
                r.fire_intensity = 0.25;
            }
            const bool is_affected =
                (r.temp_k >= cfg.affected_temp_threshold_k) ||
                (r.smoke >= cfg.affected_smoke_threshold) ||
                (r.fire_intensity >= cfg.affected_ignition_threshold);
            if (is_affected && !r.arrival_time_s.has_value()) {
                r.arrival_time_s = sim_t;
            }
        }

        // Capture horizon snapshots at 10s, 30s, 1m, 5m
        while (next_h_idx < kHorizons.size() &&
               sim_t + 1e-6 >= horizon_seconds(kHorizons[next_h_idx])) {
            result.horizons.push_back(capture_horizon(kHorizons[next_h_idx], sim_t));
            ++next_h_idx;
        }
    }

    if (!result.horizons.empty()) {
        const auto& h5 = result.horizons.back();
        std::ostringstream soss;
        soss << "Building " << input.building_id.value()
             << ": 5m affected=" << h5.affected_rooms << "/" << rooms.size()
             << " maxT=" << static_cast<int>(std::round(h5.max_temperature_k)) << "K";
        result.summary = soss.str();
    }

    const time::Timestamp t1 = current_timestamp();
    const std::uint64_t lat =
        (t1.nanoseconds() >= t0.nanoseconds()) ? (t1.nanoseconds() - t0.nanoseconds()) : 0U;
    record_latency(lat, rooms.size());
    return result;
}

core::Result<FirePredictionResult> FireBehaviourPredictor::predict_and_notify(
    const FirePredictionInput& input) {
    auto res = predict(input);
    if (!res.ok()) {
        return res;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        last_result_ = res.value();
    }
    notify_sinks(res.value());
    return res;
}

std::uint64_t FireBehaviourPredictor::register_sink(IFirePredictionSink* sink) {
    if (sink == nullptr) {
        return 0U;
    }
    const std::uint64_t sid = next_sink_id_.fetch_add(1U, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.push_back(SinkEntry{sid, sink, nullptr, true});
    return sid;
}

ScopedFirePredictionSink FireBehaviourPredictor::register_sink_scoped(IFirePredictionSink* sink) {
    return ScopedFirePredictionSink(this, register_sink(sink));
}

ScopedFirePredictionSink FireBehaviourPredictor::register_sink_fn(
    std::string name,
    std::function<core::Status(const FirePredictionResult&)> callback) {
    if (!callback) {
        return ScopedFirePredictionSink{};
    }
    auto owned = std::make_shared<FnFirePredictionSink>(std::move(name), std::move(callback));
    const std::uint64_t sid = next_sink_id_.fetch_add(1U, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.push_back(SinkEntry{sid, nullptr, std::move(owned), true});
    return ScopedFirePredictionSink(this, sid);
}

void FireBehaviourPredictor::unregister_sink(std::uint64_t sink_id) noexcept {
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.erase(std::remove_if(sinks_.begin(), sinks_.end(),
                                [sink_id](const SinkEntry& e) { return e.id == sink_id; }),
                 sinks_.end());
}

void FireBehaviourPredictor::set_config(FirePredictionConfig config) {
    if (config.dt_seconds <= 0.05 || config.dt_seconds > 5.0) {
        config.dt_seconds = 1.0;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    config_ = std::move(config);
}

FirePredictionConfig FireBehaviourPredictor::config() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return config_;
}

FirePredictionMetrics FireBehaviourPredictor::metrics() const noexcept {
    FirePredictionMetrics m;
    m.predictions_computed = predictions_computed_.load(std::memory_order_relaxed);
    m.total_rooms_simulated = total_rooms_simulated_.load(std::memory_order_relaxed);
    m.sinks_notified = sinks_notified_.load(std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(latency_mutex_);
        m.min_prediction_latency_ns = min_latency_ns_;
        m.max_prediction_latency_ns = max_latency_ns_;
        m.total_prediction_latency_ns = total_latency_ns_;
    }
    return m;
}

std::optional<FirePredictionResult> FireBehaviourPredictor::last_result() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return last_result_;
}

void FireBehaviourPredictor::notify_sinks(const FirePredictionResult& result) {
    std::vector<SinkEntry> snap;
    {
        std::lock_guard<std::mutex> lock(sink_mutex_);
        snap = sinks_;
    }
    for (const auto& e : snap) {
        if (!e.active) {
            continue;
        }
        IFirePredictionSink* target =
            e.owned_sink ? e.owned_sink.get() : e.external_sink;
        if (target != nullptr) {
            (void)target->on_fire_prediction_updated(result);
            sinks_notified_.fetch_add(1U, std::memory_order_relaxed);
        }
    }
}

void FireBehaviourPredictor::record_latency(std::uint64_t ns,
                                            std::size_t rooms) const noexcept {
    predictions_computed_.fetch_add(1U, std::memory_order_relaxed);
    total_rooms_simulated_.fetch_add(static_cast<std::uint64_t>(rooms),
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
