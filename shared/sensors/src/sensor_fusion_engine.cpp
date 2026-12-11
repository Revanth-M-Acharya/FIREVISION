#include "firevision/sensors/sensor_fusion_engine.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <set>
#include <sstream>
#include <utility>

namespace firevision::sensors {

namespace {

double clamp01(double v) noexcept {
    if (!std::isfinite(v)) {
        return 0.0;
    }
    if (v < 0.0) {
        return 0.0;
    }
    if (v > 1.0) {
        return 1.0;
    }
    return v;
}

double clamp_prob(double p) noexcept {
    constexpr double kEps = 1e-4;
    if (!std::isfinite(p)) {
        return 0.5;
    }
    return std::min(1.0 - kEps, std::max(kEps, p));
}

double logit(double p) noexcept {
    const double c = clamp_prob(p);
    return std::log(c / (1.0 - c));
}

double sigmoid(double x) noexcept {
    if (!std::isfinite(x)) {
        return 0.5;
    }
    if (x > 25.0) {
        return 1.0 - 1e-4;
    }
    if (x < -25.0) {
        return 1e-4;
    }
    return 1.0 / (1.0 + std::exp(-x));
}

double binary_entropy(double p) noexcept {
    const double c = clamp_prob(p);
    return -(c * std::log2(c) + (1.0 - c) * std::log2(1.0 - c));
}

std::int64_t age_millis(const time::Timestamp& newer,
                        const time::Timestamp& older) noexcept {
    if (newer.nanoseconds() <= older.nanoseconds()) {
        return 0;
    }
    const std::uint64_t diff_ns = newer.nanoseconds() - older.nanoseconds();
    return static_cast<std::int64_t>(diff_ns / 1000000ULL);
}

class FnFusionSink final : public IFusionOutputSink {
public:
    FnFusionSink(std::string name, std::function<core::Status(const FusionZoneSummary&)> cb)
        : name_(std::move(name)), cb_(std::move(cb)) {}

    [[nodiscard]] std::string sink_name() const override { return name_; }
    [[nodiscard]] core::Status on_fusion_updated(const FusionZoneSummary& summary) override {
        if (cb_) {
            return cb_(summary);
        }
        return core::Status::success();
    }

private:
    std::string name_;
    std::function<core::Status(const FusionZoneSummary&)> cb_;
};

// Returns weight >= 0 indicating relevance of sensor type to hypothesis, and computes
// directed evidence probability [0, 1] supporting the hypothesis given normalized observation.
struct HypothesisEvidence {
    double relevance{0.0};
    double evidence_prob{0.5};
    bool supports_positive{false};
};

HypothesisEvidence map_observation_to_hypothesis(
    FusionHypothesisKind hypothesis,
    const SensorEvidenceObservation& obs,
    double norm_act) noexcept {
    const UniversalSensorType t = obs.sensor_type;
    switch (hypothesis) {
        case FusionHypothesisKind::FireIgnition: {
            switch (t) {
                case UniversalSensorType::Flame:
                    return {1.0, obs.binary_state ? 0.96 : 0.04, obs.binary_state};
                case UniversalSensorType::ThermalCamera:
                    return {0.95, 0.03 + 0.94 * norm_act, norm_act >= 0.35};
                case UniversalSensorType::Heat:
                    return {0.92, 0.03 + 0.92 * norm_act, norm_act >= 0.35};
                case UniversalSensorType::Temperature:
                    return {0.88, 0.04 + 0.90 * norm_act, norm_act >= 0.32};
                case UniversalSensorType::Smoke:
                    return {0.85, 0.04 + 0.88 * norm_act, norm_act >= 0.30};
                case UniversalSensorType::CO:
                    return {0.80, 0.04 + 0.88 * norm_act, norm_act >= 0.30};
                case UniversalSensorType::Gas:
                    return {0.65, 0.05 + 0.85 * norm_act, norm_act >= 0.35};
                case UniversalSensorType::RgbCamera:
                    return {0.65, 0.06 + 0.82 * norm_act, norm_act >= 0.40};
                case UniversalSensorType::FireAlarm:
                    return {0.90, obs.binary_state ? 0.92 : 0.08, obs.binary_state};
                case UniversalSensorType::Sprinkler:
                    return {0.82, obs.binary_state ? 0.88 : 0.12, obs.binary_state};
                case UniversalSensorType::CO2:
                    return {0.45, 0.08 + 0.72 * norm_act, norm_act >= 0.40};
                default:
                    return {0.0, 0.5, false};
            }
        }
        case FusionHypothesisKind::SmokeSpread: {
            switch (t) {
                case UniversalSensorType::Smoke:
                    return {1.0, 0.03 + 0.94 * norm_act, norm_act >= 0.25};
                case UniversalSensorType::CO:
                    return {0.85, 0.05 + 0.88 * norm_act, norm_act >= 0.25};
                case UniversalSensorType::CO2:
                    return {0.65, 0.06 + 0.82 * norm_act, norm_act >= 0.35};
                case UniversalSensorType::RgbCamera:
                    return {0.60, 0.08 + 0.78 * norm_act, norm_act >= 0.35};
                case UniversalSensorType::Ventilation:
                case UniversalSensorType::HVAC:
                    return {0.40, 0.15 + 0.55 * norm_act, norm_act >= 0.50};
                default:
                    return {0.0, 0.5, false};
            }
        }
        case FusionHypothesisKind::EvacuationNeed: {
            switch (t) {
                case UniversalSensorType::FireAlarm:
                    return {0.95, obs.binary_state ? 0.95 : 0.05, obs.binary_state};
                case UniversalSensorType::ManualSwitch:
                    return {0.85, obs.binary_state ? 0.88 : 0.10, obs.binary_state};
                case UniversalSensorType::Flame:
                    return {0.95, obs.binary_state ? 0.95 : 0.05, obs.binary_state};
                case UniversalSensorType::Smoke:
                    return {0.90, 0.04 + 0.90 * norm_act, norm_act >= 0.25};
                case UniversalSensorType::CO:
                    return {0.88, 0.04 + 0.90 * norm_act, norm_act >= 0.25};
                case UniversalSensorType::Heat:
                case UniversalSensorType::Temperature:
                    return {0.75, 0.05 + 0.85 * norm_act, norm_act >= 0.35};
                case UniversalSensorType::Occupancy:
                case UniversalSensorType::Radar:
                case UniversalSensorType::Motion:
                    // Presence alone raises baseline priority slightly when combined with hazards,
                    // stays moderate/low without hazard corroboration (checked in cross-factor).
                    return {0.55, 0.10 + 0.55 * norm_act, norm_act >= 0.30};
                case UniversalSensorType::Door:
                    // Closed / jammed door (binary_state == false) impedes egress.
                    return {0.50, obs.binary_state ? 0.12 : 0.68, !obs.binary_state};
                case UniversalSensorType::Elevator:
                    return {0.45, obs.binary_state ? 0.65 : 0.15, obs.binary_state};
                default:
                    return {0.0, 0.5, false};
            }
        }
        case FusionHypothesisKind::OccupancyPresence: {
            switch (t) {
                case UniversalSensorType::Occupancy:
                    return {1.0, 0.04 + 0.93 * norm_act, norm_act >= 0.10};
                case UniversalSensorType::Radar:
                    return {0.95, 0.04 + 0.92 * norm_act, norm_act >= 0.10};
                case UniversalSensorType::Motion:
                    return {0.82, obs.binary_state ? 0.86 : 0.12, obs.binary_state};
                case UniversalSensorType::ThermalCamera:
                    return {0.55, 0.10 + 0.65 * norm_act, norm_act >= 0.25};
                case UniversalSensorType::RgbCamera:
                    return {0.60, 0.10 + 0.72 * norm_act, norm_act >= 0.30};
                case UniversalSensorType::CO2:
                    return {0.45, 0.10 + 0.65 * norm_act, norm_act >= 0.35};
                case UniversalSensorType::Door:
                    return {0.35, obs.binary_state ? 0.55 : 0.25, obs.binary_state};
                default:
                    return {0.0, 0.5, false};
            }
        }
        case FusionHypothesisKind::StructuralThermalRisk: {
            switch (t) {
                case UniversalSensorType::Heat:
                    return {1.0, 0.03 + 0.94 * norm_act, norm_act >= 0.40};
                case UniversalSensorType::Temperature:
                    return {0.92, 0.03 + 0.92 * norm_act, norm_act >= 0.45};
                case UniversalSensorType::ThermalCamera:
                    return {0.90, 0.03 + 0.92 * norm_act, norm_act >= 0.45};
                case UniversalSensorType::Sprinkler:
                    return {0.65, obs.binary_state ? 0.78 : 0.15, obs.binary_state};
                case UniversalSensorType::Water:
                    return {0.55, 0.08 + 0.72 * norm_act, norm_act >= 0.45};
                case UniversalSensorType::Pressure:
                    return {0.60, 0.06 + 0.78 * norm_act, norm_act >= 0.45};
                case UniversalSensorType::Power:
                    return {0.50, 0.10 + 0.65 * norm_act, norm_act >= 0.50};
                case UniversalSensorType::UPS:
                    // Low UPS battery % increases utility loss / failure risk.
                    return {0.45, 0.08 + 0.75 * norm_act, norm_act >= 0.45};
                default:
                    return {0.0, 0.5, false};
            }
        }
    }
    return {0.0, 0.5, false};
}

} // namespace

// --- ScopedFusionSink ---

ScopedFusionSink::ScopedFusionSink(SensorFusionEngine* engine, std::uint64_t sink_id) noexcept
    : engine_(engine), id_(sink_id) {}

ScopedFusionSink::~ScopedFusionSink() {
    unregister();
}

ScopedFusionSink::ScopedFusionSink(ScopedFusionSink&& other) noexcept
    : engine_(other.engine_), id_(other.id_) {
    other.engine_ = nullptr;
    other.id_ = 0U;
}

ScopedFusionSink& ScopedFusionSink::operator=(ScopedFusionSink&& other) noexcept {
    if (this != &other) {
        unregister();
        engine_ = other.engine_;
        id_ = other.id_;
        other.engine_ = nullptr;
        other.id_ = 0U;
    }
    return *this;
}

bool ScopedFusionSink::is_active() const noexcept {
    return engine_ != nullptr && id_ != 0U;
}

void ScopedFusionSink::unregister() noexcept {
    if (engine_ != nullptr && id_ != 0U) {
        engine_->unregister_sink(id_);
    }
    engine_ = nullptr;
    id_ = 0U;
}

// --- SensorEvidenceNormalizer ---

double SensorEvidenceNormalizer::normalize_activation(
    const SensorEvidenceObservation& obs) noexcept {
    const double v = obs.calibrated_value;
    switch (obs.sensor_type) {
        case UniversalSensorType::Smoke:
            // Smoke extinction (1/m): 0.0 -> 0, 0.15 alarm threshold, >= 1.5 dense.
            return clamp01(v / 1.5);
        case UniversalSensorType::Temperature:
        case UniversalSensorType::ThermalCamera:
            // Temperature (K): <= 303.15 K (30C) ambient -> >= 413.15 K (140C) confirmed fire.
            if (v <= 303.15) {
                return 0.0;
            }
            return clamp01((v - 303.15) / 110.0);
        case UniversalSensorType::Heat:
            // Heat flux (kW/m^2): <= 0.5 normal -> >= 15 kW/m^2 severe.
            return clamp01((v - 0.5) / 14.5);
        case UniversalSensorType::CO:
            // CO (ppm): <= 9 normal -> >= 149 ppm acute hazard.
            return clamp01((v - 9.0) / 140.0);
        case UniversalSensorType::CO2:
            // CO2 (ppm): <= 1000 normal -> >= 8000 ppm heavy plume.
            return clamp01((v - 1000.0) / 7000.0);
        case UniversalSensorType::Gas:
            return clamp01(v / 5000.0);
        case UniversalSensorType::Flame:
        case UniversalSensorType::Motion:
        case UniversalSensorType::Door:
        case UniversalSensorType::Window:
        case UniversalSensorType::Sprinkler:
        case UniversalSensorType::FireAlarm:
        case UniversalSensorType::ManualSwitch:
        case UniversalSensorType::Elevator:
            return (obs.binary_state || v >= 0.5) ? 1.0 : 0.0;
        case UniversalSensorType::Occupancy: {
            const double count =
                obs.integer_count > 0 ? static_cast<double>(obs.integer_count) : v;
            return clamp01(count / 25.0);
        }
        case UniversalSensorType::Radar: {
            const double cnt =
                obs.target_count > 0U ? static_cast<double>(obs.target_count) : v;
            return clamp01(cnt / 10.0);
        }
        case UniversalSensorType::RgbCamera:
            // Higher smoke obscuration or visual detection score in [0, 255] or [0, 1].
            if (v <= 1.0) {
                return clamp01(v);
            }
            return clamp01(v / 255.0);
        case UniversalSensorType::Water:
            return clamp01(v / 500.0);
        case UniversalSensorType::Pressure:
            // Overpressure or drop relative to 101325 Pa.
            return clamp01(std::abs(v - 101325.0) / 5000.0);
        case UniversalSensorType::Humidity:
            return clamp01(v / 100.0);
        case UniversalSensorType::Power:
            return clamp01(v / 100000.0);
        case UniversalSensorType::UPS:
            // Reserve deficiency: 100% healthy -> 0 risk; <= 20% critical.
            return clamp01((100.0 - v) / 80.0);
        case UniversalSensorType::HVAC:
        case UniversalSensorType::Ventilation:
            return clamp01(v / 20000.0);
        case UniversalSensorType::Unspecified:
            break;
    }
    return 0.0;
}

double SensorEvidenceNormalizer::sensor_reliability(
    const SensorEvidenceObservation& obs,
    const time::Timestamp& now,
    const FusionEngineConfig& cfg) noexcept {
    if (obs.status == SensorOperationalStatus::Faulted ||
        obs.status == SensorOperationalStatus::Decommissioned) {
        return 0.02;
    }

    double h_factor = 1.0;
    switch (obs.health) {
        case SensorHealth::Healthy: h_factor = 1.0; break;
        case SensorHealth::Degraded: h_factor = 0.65; break;
        case SensorHealth::Uncalibrated: h_factor = 0.35; break;
        case SensorHealth::Offline: h_factor = 0.05; break;
        case SensorHealth::Faulted: h_factor = 0.02; break;
        case SensorHealth::Tampered: h_factor = 0.02; break;
        case SensorHealth::Unknown: h_factor = 0.50; break;
    }

    double q_factor = 1.0;
    switch (obs.quality) {
        case SensorDataQuality::Good: q_factor = 1.0; break;
        case SensorDataQuality::Simulated: q_factor = 0.90; break;
        case SensorDataQuality::Suspect: q_factor = 0.45; break;
        case SensorDataQuality::Stale: q_factor = 0.20; break;
        case SensorDataQuality::CalibrationExpired: q_factor = 0.35; break;
        case SensorDataQuality::OutOfRange: q_factor = 0.05; break;
        case SensorDataQuality::Unknown: q_factor = 0.60; break;
    }

    const double cal_factor = obs.calibration_valid ? 1.0 : 0.40;
    const double conf_factor = 0.25 + 0.75 * clamp01(obs.sensor_confidence);

    double age_factor = 1.0;
    const std::int64_t age_ms = age_millis(now, obs.event_time);
    const double half_life_ms =
        static_cast<double>(std::max<std::int64_t>(1, cfg.decay_half_life.count()));
    const double stale_ms =
        static_cast<double>(std::max<std::int64_t>(1, cfg.stale_horizon.count()));
    if (age_ms > 0) {
        age_factor = std::exp(-0.6931471805599453 * static_cast<double>(age_ms) / half_life_ms);
        if (static_cast<double>(age_ms) > stale_ms) {
            age_factor *= 0.15;
        }
    }

    return clamp01(h_factor * q_factor * cal_factor * conf_factor * age_factor);
}

std::vector<UniversalSensorType> SensorEvidenceNormalizer::expected_modalities_for(
    FusionHypothesisKind hypothesis) {
    switch (hypothesis) {
        case FusionHypothesisKind::FireIgnition:
            return {UniversalSensorType::Smoke, UniversalSensorType::Temperature,
                    UniversalSensorType::Flame, UniversalSensorType::CO};
        case FusionHypothesisKind::SmokeSpread:
            return {UniversalSensorType::Smoke, UniversalSensorType::CO,
                    UniversalSensorType::CO2};
        case FusionHypothesisKind::EvacuationNeed:
            return {UniversalSensorType::Smoke, UniversalSensorType::Occupancy,
                    UniversalSensorType::Door, UniversalSensorType::FireAlarm};
        case FusionHypothesisKind::OccupancyPresence:
            return {UniversalSensorType::Occupancy, UniversalSensorType::Motion,
                    UniversalSensorType::Radar};
        case FusionHypothesisKind::StructuralThermalRisk:
            return {UniversalSensorType::Heat, UniversalSensorType::Temperature,
                    UniversalSensorType::Pressure, UniversalSensorType::Power};
    }
    return {};
}

// --- SensorFusionEngine ---

SensorFusionEngine::SensorFusionEngine(FusionEngineConfig config,
                                       std::string instance_id,
                                       const time::TimeProvider* time_provider)
    : config_(std::move(config)),
      instance_id_(instance_id.empty() ? "sensor-fusion-engine" : std::move(instance_id)),
      time_provider_(time_provider != nullptr ? time_provider : &default_time_) {}

SensorFusionEngine::~SensorFusionEngine() = default;

time::Timestamp SensorFusionEngine::current_timestamp() const noexcept {
    if (time_provider_ != nullptr) {
        return time_provider_->steady_clock().now();
    }
    return time::Timestamp(1000ULL, time::ClockDomain::Steady);
}

FusionScopeKey SensorFusionEngine::make_scope_key(
    const SensorBuildingMapping& mapping) noexcept {
    return FusionScopeKey{mapping.building_id, mapping.floor_id, mapping.zone_id, mapping.room_id};
}

DeliveryAck SensorFusionEngine::on_sensor_event(const SensorEvent& event) {
    if (!event.sensor_id.is_valid()) {
        return DeliveryAck{event.event_id, instance_id_, false, "Invalid SensorId"};
    }
    if (event.kind == SensorEventKind::SensorRemoved) {
        remove_sensor(event.sensor_id);
        return DeliveryAck{event.event_id, instance_id_, true, "Sensor removed"};
    }
    if (event.kind == SensorEventKind::HealthChanged ||
        event.kind == SensorEventKind::WatchdogExpired) {
        update_sensor_health(
            event.sensor_id, event.health,
            event.event_time.nanoseconds() > 0U ? event.event_time : current_timestamp());
        return DeliveryAck{event.event_id, instance_id_, true, "Health updated"};
    }
    if ((event.kind == SensorEventKind::SensorRegistered ||
         event.kind == SensorEventKind::LifecycleChanged ||
         event.kind == SensorEventKind::CalibrationChanged) &&
        !event.sample.has_value()) {
        return DeliveryAck{event.event_id, instance_id_, true, "Control event acknowledged"};
    }

    auto res = ingest_sensor_event(event);
    if (!res.ok()) {
        return DeliveryAck{event.event_id, instance_id_, false, res.status().message};
    }
    return DeliveryAck{event.event_id, instance_id_, true, {}};
}

core::Result<FusionZoneSummary> SensorFusionEngine::ingest_sensor_event(const SensorEvent& event) {
    if (!event.sensor_id.is_valid() || event.sensor_type == UniversalSensorType::Unspecified) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument, "Invalid SensorEvent identity or type");
    }

    const time::Timestamp now =
        event.event_time.nanoseconds() > 0U ? event.event_time : current_timestamp();

    SensorEvidenceObservation obs;
    obs.sensor_id = event.sensor_id;
    obs.sensor_type = event.sensor_type;
    obs.mapping = event.building_mapping;
    obs.location = event.location;
    obs.health = event.health == SensorHealth::Unknown ? SensorHealth::Healthy : event.health;
    obs.status = event.status;
    obs.event_time = now;
    obs.receive_time = event.publish_time.nanoseconds() > 0U ? event.publish_time : now;

    if (event.sample.has_value()) {
        const auto& s = *event.sample;
        obs.payload_kind = s.payload_kind;
        obs.calibrated_value = s.calibrated_value;
        obs.binary_state = s.binary_state;
        obs.integer_count = s.integer_count;
        obs.target_count = s.target_count;
        obs.sensor_confidence = s.confidence;
        obs.quality = s.quality;
        obs.calibration_valid = (s.quality != SensorDataQuality::CalibrationExpired);
        obs.simulated = s.simulated;
        obs.sequence = s.sequence;
        if (s.event_time.nanoseconds() > 0U) {
            obs.event_time = s.event_time;
        }
    } else {
        obs.payload_kind = default_capabilities_for(event.sensor_type).payload_kind;
        obs.sensor_confidence = (obs.health == SensorHealth::Healthy) ? 0.90 : 0.25;
        obs.quality = SensorDataQuality::Good;
        obs.sequence = event.sequence;
    }

    obs.normalized_activation = SensorEvidenceNormalizer::normalize_activation(obs);

    const FusionScopeKey scope = make_scope_key(obs.mapping);
    FusionZoneSummary summary;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (scopes_.find(scope) == scopes_.end() && scopes_.size() >= config_.max_scopes) {
            return core::Status::failure(
                core::ErrorCode::InvalidArgument, "Fusion scope capacity exceeded");
        }
        auto& bucket = scopes_[scope];
        if (bucket.observations.find(obs.sensor_id) == bucket.observations.end() &&
            bucket.observations.size() >= config_.max_sensors_per_scope) {
            return core::Status::failure(
                core::ErrorCode::InvalidArgument, "Fusion sensors-per-scope capacity exceeded");
        }
        bucket.observations[obs.sensor_id] = obs;
        sensor_to_scope_[obs.sensor_id] = scope;
        if (obs.normalized_activation >= 0.45) {
            bucket.had_prior_elevated_hazard = true;
            bucket.last_elevated_at = now;
        }
        events_ingested_.fetch_add(1U, std::memory_order_relaxed);

        summary = compute_summary_locked(scope, bucket, now);
        bucket.latest = summary;
    }

    notify_sinks(summary);
    return summary;
}

core::Result<FusionZoneSummary> SensorFusionEngine::ingest_descriptor_and_sample(
    const UniversalSensorDescriptor& descriptor,
    const SensorSample& sample) {
    SensorEvent ev;
    ev.event_id = sample.sequence;
    ev.sequence = sample.sequence;
    ev.kind = SensorEventKind::SampleReceived;
    ev.topic = make_sensor_topic(descriptor.type, ev.kind);
    ev.sensor_id = descriptor.id;
    ev.sensor_type = descriptor.type;
    ev.building_mapping = descriptor.building_mapping;
    ev.location = descriptor.location;
    ev.sample = sample;
    ev.health = descriptor.health;
    ev.status = descriptor.status;
    ev.event_time = sample.event_time;
    ev.publish_time = sample.receive_time;
    return ingest_sensor_event(ev);
}

void SensorFusionEngine::update_sensor_health(domain::ids::SensorId sensor_id,
                                              SensorHealth health,
                                              const time::Timestamp& now) {
    std::optional<FusionZoneSummary> updated;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto sit = sensor_to_scope_.find(sensor_id);
        if (sit == sensor_to_scope_.end()) {
            return;
        }
        auto bit = scopes_.find(sit->second);
        if (bit == scopes_.end()) {
            return;
        }
        auto oit = bit->second.observations.find(sensor_id);
        if (oit != bit->second.observations.end()) {
            oit->second.health = health;
            if (health == SensorHealth::Faulted || health == SensorHealth::Tampered ||
                health == SensorHealth::Offline) {
                oit->second.quality = SensorDataQuality::Suspect;
            }
            updated = compute_summary_locked(bit->first, bit->second, now);
            bit->second.latest = updated;
        }
    }
    if (updated.has_value()) {
        notify_sinks(*updated);
    }
}

bool SensorFusionEngine::remove_sensor(domain::ids::SensorId sensor_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto sit = sensor_to_scope_.find(sensor_id);
    if (sit == sensor_to_scope_.end()) {
        return false;
    }
    auto bit = scopes_.find(sit->second);
    if (bit != scopes_.end()) {
        bit->second.observations.erase(sensor_id);
        if (bit->second.observations.empty()) {
            scopes_.erase(bit);
        }
    }
    sensor_to_scope_.erase(sit);
    return true;
}

std::size_t SensorFusionEngine::prune_stale(const time::Timestamp& now) {
    std::size_t removed = 0U;
    std::lock_guard<std::mutex> lock(mutex_);
    const std::int64_t horizon_ms = std::max<std::int64_t>(1, config_.stale_horizon.count());
    for (auto bit = scopes_.begin(); bit != scopes_.end();) {
        for (auto oit = bit->second.observations.begin(); oit != bit->second.observations.end();) {
            if (age_millis(now, oit->second.event_time) > horizon_ms) {
                sensor_to_scope_.erase(oit->first);
                oit = bit->second.observations.erase(oit);
                ++removed;
            } else {
                ++oit;
            }
        }
        if (bit->second.observations.empty()) {
            bit = scopes_.erase(bit);
        } else {
            ++bit;
        }
    }
    stale_sensors_pruned_.fetch_add(removed, std::memory_order_relaxed);
    return removed;
}

core::Result<FusionZoneSummary> SensorFusionEngine::evaluate_scope(
    const FusionScopeKey& scope,
    const time::Timestamp& now) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = scopes_.find(scope);
    if (it == scopes_.end()) {
        return core::Status::failure(
            core::ErrorCode::NotFound, "No observations tracked for requested FusionScopeKey");
    }
    return compute_summary_locked(it->first, it->second, now);
}

std::optional<FusionZoneSummary> SensorFusionEngine::latest_summary(
    const FusionScopeKey& scope) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = scopes_.find(scope);
    if (it == scopes_.end()) {
        return std::nullopt;
    }
    return it->second.latest;
}

std::vector<FusionZoneSummary> SensorFusionEngine::all_summaries() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<FusionZoneSummary> out;
    out.reserve(scopes_.size());
    for (const auto& kv : scopes_) {
        if (kv.second.latest.has_value()) {
            out.push_back(*kv.second.latest);
        }
    }
    return out;
}

std::vector<SensorEvidenceObservation> SensorFusionEngine::scope_observations(
    const FusionScopeKey& scope) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<SensorEvidenceObservation> out;
    const auto it = scopes_.find(scope);
    if (it == scopes_.end()) {
        return out;
    }
    out.reserve(it->second.observations.size());
    for (const auto& kv : it->second.observations) {
        out.push_back(kv.second);
    }
    return out;
}

std::uint64_t SensorFusionEngine::register_sink(IFusionOutputSink* sink) {
    if (sink == nullptr) {
        return 0U;
    }
    const std::uint64_t sid = next_sink_id_.fetch_add(1U, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.push_back(SinkEntry{sid, sink, nullptr, true});
    return sid;
}

ScopedFusionSink SensorFusionEngine::register_sink_scoped(IFusionOutputSink* sink) {
    return ScopedFusionSink(this, register_sink(sink));
}

ScopedFusionSink SensorFusionEngine::register_sink_fn(
    std::string name,
    std::function<core::Status(const FusionZoneSummary&)> callback) {
    if (!callback) {
        return ScopedFusionSink{};
    }
    auto owned = std::make_shared<FnFusionSink>(std::move(name), std::move(callback));
    const std::uint64_t sid = next_sink_id_.fetch_add(1U, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.push_back(SinkEntry{sid, nullptr, std::move(owned), true});
    return ScopedFusionSink(this, sid);
}

void SensorFusionEngine::unregister_sink(std::uint64_t sink_id) noexcept {
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.erase(std::remove_if(sinks_.begin(), sinks_.end(),
                                [sink_id](const SinkEntry& e) { return e.id == sink_id; }),
                 sinks_.end());
}

void SensorFusionEngine::set_config(FusionEngineConfig config) {
    std::lock_guard<std::mutex> lock(mutex_);
    config_ = std::move(config);
}

FusionEngineConfig SensorFusionEngine::config() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return config_;
}

FusionEngineMetrics SensorFusionEngine::metrics() const noexcept {
    FusionEngineMetrics m;
    m.events_ingested = events_ingested_.load(std::memory_order_relaxed);
    m.assessments_computed = assessments_computed_.load(std::memory_order_relaxed);
    m.sinks_notified = sinks_notified_.load(std::memory_order_relaxed);
    m.conflicts_detected = conflicts_detected_.load(std::memory_order_relaxed);
    m.outliers_downweighted = outliers_downweighted_.load(std::memory_order_relaxed);
    m.false_alarms_flagged = false_alarms_flagged_.load(std::memory_order_relaxed);
    m.degraded_assessments = degraded_assessments_.load(std::memory_order_relaxed);
    m.stale_sensors_pruned = stale_sensors_pruned_.load(std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        m.active_scopes = scopes_.size();
        m.tracked_sensors = sensor_to_scope_.size();
    }
    {
        std::lock_guard<std::mutex> lock(latency_mutex_);
        m.min_fusion_latency_ns = min_latency_ns_;
        m.max_fusion_latency_ns = max_latency_ns_;
        m.total_fusion_latency_ns = total_latency_ns_;
    }
    return m;
}

void SensorFusionEngine::notify_sinks(const FusionZoneSummary& summary) {
    std::vector<SinkEntry> snapshot;
    {
        std::lock_guard<std::mutex> lock(sink_mutex_);
        snapshot = sinks_;
    }
    for (const auto& entry : snapshot) {
        if (!entry.active) {
            continue;
        }
        IFusionOutputSink* target =
            entry.owned_sink ? entry.owned_sink.get() : entry.external_sink;
        if (target != nullptr) {
            (void)target->on_fusion_updated(summary);
            sinks_notified_.fetch_add(1U, std::memory_order_relaxed);
        }
    }
}

void SensorFusionEngine::record_latency(std::uint64_t ns) noexcept {
    std::lock_guard<std::mutex> lock(latency_mutex_);
    if (min_latency_ns_ == 0U || ns < min_latency_ns_) {
        min_latency_ns_ = ns;
    }
    if (ns > max_latency_ns_) {
        max_latency_ns_ = ns;
    }
    total_latency_ns_ += ns;
}

FusionZoneSummary SensorFusionEngine::compute_summary_locked(
    const FusionScopeKey& scope,
    const ScopeBucket& bucket,
    const time::Timestamp& now) const {
    const time::Timestamp t0 = current_timestamp();

    FusionZoneSummary summary;
    summary.scope = scope;
    summary.assessment_sequence = next_summary_seq_.fetch_add(1U, std::memory_order_relaxed);
    summary.assessed_at = now;

    // Extract physical parameter estimates across active sensors in scope.
    double temp_weighted_sum = 0.0;
    double temp_weights = 0.0;
    double smoke_max = 0.0;
    double co_max = 0.0;
    std::uint32_t occ_est = 0U;

    for (const auto& kv : bucket.observations) {
        const auto& obs = kv.second;
        if (obs.simulated) {
            summary.any_simulated = true;
        }
        const double rel = SensorEvidenceNormalizer::sensor_reliability(obs, now, config_);
        if (obs.sensor_type == UniversalSensorType::Temperature ||
            obs.sensor_type == UniversalSensorType::ThermalCamera) {
            if (std::isfinite(obs.calibrated_value) && obs.calibrated_value >= 150.0) {
                temp_weighted_sum += obs.calibrated_value * rel;
                temp_weights += rel;
            }
        } else if (obs.sensor_type == UniversalSensorType::Smoke &&
                   obs.quality != SensorDataQuality::OutOfRange &&
                   obs.health != SensorHealth::Faulted) {
            smoke_max = std::max(smoke_max, std::max(0.0, obs.calibrated_value));
        } else if (obs.sensor_type == UniversalSensorType::CO &&
                   obs.quality != SensorDataQuality::OutOfRange &&
                   obs.health != SensorHealth::Faulted) {
            co_max = std::max(co_max, std::max(0.0, obs.calibrated_value));
        } else if (obs.sensor_type == UniversalSensorType::Occupancy) {
            const auto cnt = static_cast<std::uint32_t>(
                std::max<std::int64_t>(0, obs.integer_count > 0 ? obs.integer_count
                                                               : static_cast<std::int64_t>(obs.calibrated_value)));
            occ_est = std::max(occ_est, cnt);
        } else if (obs.sensor_type == UniversalSensorType::Radar) {
            const auto cnt = std::max(
                obs.target_count,
                static_cast<std::uint32_t>(std::max(0.0, obs.calibrated_value)));
            occ_est = std::max(occ_est, cnt);
        }
    }

    summary.estimated_temperature_kelvin =
        temp_weights > 1e-6 ? (temp_weighted_sum / temp_weights) : 293.15;
    summary.estimated_smoke_density = smoke_max;
    summary.estimated_co_ppm = co_max;
    summary.estimated_occupants = occ_est;

    const std::array<FusionHypothesisKind, kFusionHypothesisCount> kKinds = {
        FusionHypothesisKind::FireIgnition,
        FusionHypothesisKind::SmokeSpread,
        FusionHypothesisKind::EvacuationNeed,
        FusionHypothesisKind::OccupancyPresence,
        FusionHypothesisKind::StructuralThermalRisk,
    };

    summary.assessments.reserve(kKinds.size());
    double rel_sum = 0.0;
    double epi_max = 0.0;
    double ale_max = 0.0;

    for (const FusionHypothesisKind hk : kKinds) {
        FusedAssessment a = compute_hypothesis_locked(hk, scope, bucket, now);
        rel_sum += a.reliability;
        epi_max = std::max(epi_max, a.uncertainty.epistemic_uncertainty);
        ale_max = std::max(ale_max, a.uncertainty.aleatoric_uncertainty);
        if (a.conflict.has_conflict) {
            summary.any_conflict = true;
        }
        if (a.false_alarm.likely_false_alarm) {
            summary.any_false_alarm_suppressed = true;
        }
        if (a.missing_data.degraded_mode) {
            summary.degraded_mode = true;
        }
        switch (hk) {
            case FusionHypothesisKind::FireIgnition:
                summary.fire_probability = a.probability;
                summary.fire_confidence = a.confidence;
                break;
            case FusionHypothesisKind::SmokeSpread:
                summary.smoke_probability = a.probability;
                break;
            case FusionHypothesisKind::EvacuationNeed:
                summary.evacuation_need_probability = a.probability;
                summary.evacuation_confidence = a.confidence;
                break;
            case FusionHypothesisKind::OccupancyPresence:
                summary.occupancy_probability = a.probability;
                break;
            case FusionHypothesisKind::StructuralThermalRisk:
                summary.structural_risk_probability = a.probability;
                break;
        }
        summary.assessments.push_back(std::move(a));
    }

    summary.overall_reliability =
        clamp01(rel_sum / static_cast<double>(kFusionHypothesisCount));
    summary.overall_uncertainty.epistemic_uncertainty = epi_max;
    summary.overall_uncertainty.aleatoric_uncertainty = ale_max;
    summary.overall_uncertainty.total_uncertainty =
        clamp01(std::sqrt(epi_max * epi_max + ale_max * ale_max));
    summary.overall_uncertainty.credible_interval_low =
        clamp01(summary.fire_probability - 0.5 * summary.overall_uncertainty.total_uncertainty);
    summary.overall_uncertainty.credible_interval_high =
        clamp01(summary.fire_probability + 0.5 * summary.overall_uncertainty.total_uncertainty);

    std::ostringstream oss;
    oss << std::fixed;
    oss.precision(2);
    oss << scope.to_string() << " fire=" << summary.fire_probability
        << " evac=" << summary.evacuation_need_probability
        << " occ=" << summary.occupancy_probability
        << " rel=" << summary.overall_reliability;
    if (summary.any_false_alarm_suppressed) {
        oss << " [FALSE_ALARM_SUPPRESSED]";
    }
    if (summary.any_conflict) {
        oss << " [CONFLICT_RESOLVED]";
    }
    if (summary.degraded_mode) {
        oss << " [DEGRADED]";
    }
    summary.summary = oss.str();

    assessments_computed_.fetch_add(kFusionHypothesisCount, std::memory_order_relaxed);
    const time::Timestamp t1 = current_timestamp();
    if (t1.nanoseconds() >= t0.nanoseconds()) {
        const std::uint64_t lat = t1.nanoseconds() - t0.nanoseconds();
        const_cast<SensorFusionEngine*>(this)->record_latency(lat);
    }
    return summary;
}

FusedAssessment SensorFusionEngine::compute_hypothesis_locked(
    FusionHypothesisKind hypothesis,
    const FusionScopeKey& scope,
    const ScopeBucket& bucket,
    const time::Timestamp& now) const {
    FusedAssessment out;
    out.assessment_id = next_assessment_id_.fetch_add(1U, std::memory_order_relaxed);
    out.hypothesis = hypothesis;
    out.scope = scope;
    out.fused_at = now;
    out.conflict.strategy_used = config_.conflict_strategy;

    const double prior = [&]() noexcept {
        switch (hypothesis) {
            case FusionHypothesisKind::FireIgnition: return config_.prior_fire;
            case FusionHypothesisKind::SmokeSpread: return config_.prior_smoke;
            case FusionHypothesisKind::EvacuationNeed: return config_.prior_evacuation;
            case FusionHypothesisKind::OccupancyPresence: return config_.prior_occupancy;
            case FusionHypothesisKind::StructuralThermalRisk: return config_.prior_structural;
        }
        return config_.prior_fire;
    }();

    // Missing data tracking
    out.missing_data.expected_modalities =
        SensorEvidenceNormalizer::expected_modalities_for(hypothesis);
    std::set<UniversalSensorType> observed_types;

    struct EvidenceItem {
        domain::ids::SensorId id{};
        UniversalSensorType type{UniversalSensorType::Unspecified};
        double relevance{0.0};
        double prob{0.5};
        double reliability{0.0};
        bool stale{false};
        bool faulted{false};
        bool positive{false};
        bool outlier{false};
        double raw_weight{0.0};
        SensorHealth health{SensorHealth::Unknown};
        SensorDataQuality quality{SensorDataQuality::Unknown};
        time::Timestamp ts{};
    };
    std::vector<EvidenceItem> items;

    std::size_t stale_cnt = 0U;
    std::size_t faulted_cnt = 0U;
    std::size_t fresh_valid_cnt = 0U;
    bool has_high_humidity = false;
    bool has_ambient_temp = false;
    bool has_elevated_temp_or_heat = false;
    bool has_elevated_flame = false;
    bool has_elevated_co = false;
    bool has_elevated_smoke = false;
    bool has_faulted_spike = false;
    bool has_elevated_occupancy = false;
    bool has_closed_door = false;
    bool has_alarm_or_manual = false;

    const std::int64_t stale_horizon_ms =
        std::max<std::int64_t>(1, config_.stale_horizon.count());
    const std::int64_t corr_window_ms =
        std::max<std::int64_t>(1, config_.corroboration_window.count());

    for (const auto& kv : bucket.observations) {
        const auto& obs = kv.second;
        const double act = obs.normalized_activation;
        const std::int64_t age = age_millis(now, obs.event_time);
        const bool is_stale = (age > stale_horizon_ms) || (obs.quality == SensorDataQuality::Stale);
        const bool is_faulted =
            (obs.health == SensorHealth::Faulted || obs.health == SensorHealth::Tampered ||
             obs.health == SensorHealth::Offline ||
             obs.quality == SensorDataQuality::OutOfRange ||
             obs.status == SensorOperationalStatus::Faulted);

        if (obs.sensor_type == UniversalSensorType::Humidity && obs.calibrated_value >= 80.0 &&
            !is_faulted && !is_stale) {
            has_high_humidity = true;
        }
        if ((obs.sensor_type == UniversalSensorType::Temperature ||
             obs.sensor_type == UniversalSensorType::ThermalCamera) &&
            !is_faulted && !is_stale) {
            if (act < 0.20) {
                has_ambient_temp = true;
            } else if (act >= 0.35) {
                has_elevated_temp_or_heat = true;
            }
        }
        if (obs.sensor_type == UniversalSensorType::Heat && !is_faulted && !is_stale &&
            act >= 0.35) {
            has_elevated_temp_or_heat = true;
        }
        if (obs.sensor_type == UniversalSensorType::Flame && !is_faulted && !is_stale &&
            obs.binary_state) {
            has_elevated_flame = true;
        }
        if (obs.sensor_type == UniversalSensorType::CO && !is_faulted && !is_stale &&
            act >= 0.30) {
            has_elevated_co = true;
        }
        if (obs.sensor_type == UniversalSensorType::Smoke && !is_stale) {
            if (is_faulted && act >= 0.35) {
                has_faulted_spike = true;
            } else if (!is_faulted && act >= 0.30) {
                has_elevated_smoke = true;
            }
        }
        if ((obs.sensor_type == UniversalSensorType::Occupancy ||
             obs.sensor_type == UniversalSensorType::Radar ||
             obs.sensor_type == UniversalSensorType::Motion) &&
            !is_faulted && !is_stale && act >= 0.15) {
            has_elevated_occupancy = true;
        }
        if (obs.sensor_type == UniversalSensorType::Door && !is_faulted && !is_stale &&
            !obs.binary_state) {
            has_closed_door = true;
        }
        if ((obs.sensor_type == UniversalSensorType::FireAlarm ||
             obs.sensor_type == UniversalSensorType::ManualSwitch) &&
            !is_faulted && !is_stale && obs.binary_state) {
            has_alarm_or_manual = true;
        }

        const HypothesisEvidence he = map_observation_to_hypothesis(hypothesis, obs, act);
        if (he.relevance <= 0.0) {
            continue;
        }
        if (is_stale) {
            ++stale_cnt;
        }
        if (is_faulted) {
            ++faulted_cnt;
            if (he.supports_positive) {
                has_faulted_spike = true;
            }
        }
        if (!is_stale && !is_faulted) {
            observed_types.insert(obs.sensor_type);
            ++fresh_valid_cnt;
        }

        const double rel = SensorEvidenceNormalizer::sensor_reliability(obs, now, config_);
        EvidenceItem item;
        item.id = obs.sensor_id;
        item.type = obs.sensor_type;
        item.relevance = he.relevance;
        item.prob = he.evidence_prob;
        item.reliability = rel;
        item.stale = is_stale;
        item.faulted = is_faulted;
        item.positive = (he.supports_positive && !is_faulted && !is_stale && age <= corr_window_ms);
        item.raw_weight = he.relevance * (is_stale && config_.missing_data_policy ==
                                                          MissingDataPolicy::PriorFallback
                                              ? 0.0
                                              : rel);
        item.health = obs.health;
        item.quality = obs.quality;
        item.ts = obs.event_time;
        items.push_back(item);
    }

    for (const auto mod : out.missing_data.expected_modalities) {
        if (observed_types.find(mod) != observed_types.end()) {
            out.missing_data.observed_modalities.push_back(mod);
        } else {
            out.missing_data.missing_modalities.push_back(mod);
        }
    }
    out.missing_data.stale_sensor_count = stale_cnt;
    out.missing_data.faulted_sensor_count = faulted_cnt;
    const std::size_t exp_cnt = out.missing_data.expected_modalities.size();
    out.missing_data.missing_ratio =
        exp_cnt > 0U
            ? clamp01(static_cast<double>(out.missing_data.missing_modalities.size()) /
                      static_cast<double>(exp_cnt))
            : 0.0;
    out.missing_data.degraded_mode =
        (out.missing_data.missing_ratio >= 0.5 || stale_cnt > 0U || faulted_cnt > 0U ||
         fresh_valid_cnt < config_.min_modalities_for_full_confidence);

    if (items.empty() ||
        (fresh_valid_cnt == 0U &&
         config_.missing_data_policy == MissingDataPolicy::RequireMinimumModalities)) {
        out.probability = prior;
        out.confidence = 0.0;
        out.reliability = 0.0;
        out.quality = FusionQualityLevel::InsufficientEvidence;
        out.active = false;
        out.uncertainty.epistemic_uncertainty = 1.0;
        out.uncertainty.aleatoric_uncertainty = 0.5;
        out.uncertainty.total_uncertainty = 1.0;
        out.uncertainty.credible_interval_low = 0.0;
        out.uncertainty.credible_interval_high = 1.0;
        if (stale_cnt > 0U) {
            out.false_alarm.reason = FalseAlarmReason::StaleOnlyEvidence;
        }
        degraded_assessments_.fetch_add(1U, std::memory_order_relaxed);
        out.summary = "Insufficient valid sensor evidence";
        return out;
    }

    // Conflict & outlier analysis among weighted items
    double w_sum = 0.0;
    double weighted_mean = 0.0;
    for (const auto& it : items) {
        const double w = std::max(1e-4, it.raw_weight);
        weighted_mean += w * it.prob;
        w_sum += w;
    }
    weighted_mean = w_sum > 0.0 ? (weighted_mean / w_sum) : prior;

    // Robust median baseline (weighted/unweighted sorted probs of non-faulted items)
    std::vector<double> healthy_probs;
    healthy_probs.reserve(items.size());
    for (const auto& it : items) {
        if (!it.faulted) {
            healthy_probs.push_back(it.prob);
        }
    }
    if (healthy_probs.empty()) {
        for (const auto& it : items) {
            healthy_probs.push_back(it.prob);
        }
    }
    std::sort(healthy_probs.begin(), healthy_probs.end());
    const std::size_t hp_n = healthy_probs.size();
    const double median_prob =
        (hp_n % 2U == 1U)
            ? healthy_probs[hp_n / 2U]
            : 0.5 * (healthy_probs[hp_n / 2U - 1U] + healthy_probs[hp_n / 2U]);

    double var_num = 0.0;
    for (const auto& it : items) {
        const double w = std::max(1e-4, it.raw_weight);
        const double diff = it.prob - weighted_mean;
        var_num += w * diff * diff;
    }
    const double weighted_std = std::sqrt(w_sum > 0.0 ? (var_num / w_sum) : 0.0);
    // Max possible binary std is 0.5 -> scale to [0, 1] conflict score.
    out.conflict.conflict_score = clamp01(weighted_std * 2.0);
    out.conflict.has_conflict = (items.size() >= 2U &&
                                 out.conflict.conflict_score >= config_.conflict_threshold);

    const double outlier_scale = std::max(0.12, weighted_std);
    for (auto& it : items) {
        const double dev = std::abs(it.prob - median_prob);
        if (items.size() >= 3U && (dev > config_.outlier_z_threshold * outlier_scale || it.faulted)) {
            if (dev > 0.35 || it.faulted) {
                it.outlier = true;
                it.raw_weight *= 0.10; // Downweight outlier
                out.conflict.outlier_sensor_ids.push_back(it.id);
                outliers_downweighted_.fetch_add(1U, std::memory_order_relaxed);
            }
        } else if (out.conflict.has_conflict && std::abs(it.prob - weighted_mean) > 0.25) {
            out.conflict.disagreeing_sensor_ids.push_back(it.id);
        }
    }
    if (out.conflict.has_conflict) {
        conflicts_detected_.fetch_add(1U, std::memory_order_relaxed);
    }

    // Fuse probabilities using configured strategy
    double fused_prob = [&]() noexcept {
        switch (config_.conflict_strategy) {
            case ConflictResolutionStrategy::ReliabilityWeightedBayesian: {
                constexpr double kEvidenceGain = 1.85;
                double log_odds = logit(prior);
                for (const auto& it : items) {
                    log_odds += it.raw_weight * kEvidenceGain * logit(it.prob);
                }
                return sigmoid(log_odds);
            }
            case ConflictResolutionStrategy::DempsterShaferBelief: {
                // Dempster's rule of combination on binary frame {Theta, Empty, Ignorance}
                // mapped via mass m(T) = r * p, m(F) = r * (1-p), m(Theta) = 1 - r
                double m_t = prior * 0.1;
                double m_f = (1.0 - prior) * 0.1;
                double m_u = 0.9;
                for (const auto& it : items) {
                    const double r = clamp01(it.raw_weight);
                    const double mt2 = r * it.prob;
                    const double mf2 = r * (1.0 - it.prob);
                    const double mu2 = 1.0 - r;
                    const double k = m_t * mf2 + m_f * mt2;
                    const double norm = std::max(1e-6, 1.0 - k);
                    const double next_t = (m_t * mt2 + m_t * mu2 + m_u * mt2) / norm;
                    const double next_f = (m_f * mf2 + m_f * mu2 + m_u * mf2) / norm;
                    const double next_u = (m_u * mu2) / norm;
                    m_t = next_t;
                    m_f = next_f;
                    m_u = next_u;
                }
                // Pignistic probability BetP(T) = m_t + 0.5 * m_u
                return clamp01(m_t + 0.5 * m_u);
            }
            case ConflictResolutionStrategy::ConservativeSafetyMax: {
                double max_p = prior;
                for (const auto& it : items) {
                    if (!it.faulted && !it.stale && it.reliability >= 0.40) {
                        max_p = std::max(max_p, it.prob);
                    }
                }
                return max_p;
            }
            case ConflictResolutionStrategy::MedianConsensus: {
                return median_prob;
            }
        }
        return prior;
    }();

    // Evacuation cross-factor coupling: active hazard + occupancy + closed door intensifies need.
    if (hypothesis == FusionHypothesisKind::EvacuationNeed) {
        const bool any_hazard =
            (has_elevated_smoke || has_elevated_temp_or_heat || has_elevated_flame ||
             has_elevated_co || has_alarm_or_manual);
        if (!any_hazard && has_elevated_occupancy) {
            // Occupied building without hazard is normal occupancy, not an evacuation trigger.
            fused_prob = std::min(fused_prob, 0.18);
        } else if (any_hazard && has_elevated_occupancy) {
            fused_prob = clamp01(fused_prob + (has_closed_door ? 0.18 : 0.12));
        }
    }

    // Count distinct positive corroborating modalities (non-faulted, non-stale)
    std::set<UniversalSensorType> positive_mods;
    for (const auto& it : items) {
        if (it.positive && !it.outlier) {
            positive_mods.insert(it.type);
        }
    }
    out.false_alarm.corroborating_modalities = positive_mods.size();

    // False Alarm Detection for hazard hypotheses
    const bool is_hazard_hypothesis =
        (hypothesis == FusionHypothesisKind::FireIgnition ||
         hypothesis == FusionHypothesisKind::SmokeSpread ||
         hypothesis == FusionHypothesisKind::StructuralThermalRisk);
    if (is_hazard_hypothesis) {
        if (fresh_valid_cnt == 0U && stale_cnt > 0U) {
            out.false_alarm.likely_false_alarm = true;
            out.false_alarm.false_alarm_probability = 0.85;
            out.false_alarm.reason = FalseAlarmReason::StaleOnlyEvidence;
            fused_prob = std::min(fused_prob, 0.25);
        } else if (has_faulted_spike && positive_mods.empty()) {
            out.false_alarm.likely_false_alarm = true;
            out.false_alarm.false_alarm_probability = 0.90;
            out.false_alarm.reason = FalseAlarmReason::OutOfRangeOrFaulted;
            fused_prob = std::min(fused_prob, 0.15);
        } else if (hypothesis == FusionHypothesisKind::FireIgnition && has_elevated_smoke &&
                   has_high_humidity && has_ambient_temp && !has_elevated_temp_or_heat &&
                   !has_elevated_flame && !has_elevated_co && positive_mods.size() <= 1U) {
            out.false_alarm.likely_false_alarm = true;
            out.false_alarm.false_alarm_probability = 0.82;
            out.false_alarm.reason = FalseAlarmReason::SteamOrHumidityInterference;
            fused_prob = std::min(fused_prob, config_.single_sensor_probability_cap);
        } else if (positive_mods.size() == 1U && fused_prob >= config_.activation_threshold) {
            const UniversalSensorType sole = *positive_mods.begin();
            const bool cross_corroborated_by_room_fire =
                (hypothesis == FusionHypothesisKind::SmokeSpread &&
                 (has_elevated_temp_or_heat || has_elevated_flame)) ||
                (hypothesis == FusionHypothesisKind::StructuralThermalRisk &&
                 (has_elevated_flame || has_elevated_smoke));
            const bool allow_override =
                cross_corroborated_by_room_fire ||
                (config_.allow_critical_single_source_override &&
                 (sole == UniversalSensorType::FireAlarm || sole == UniversalSensorType::Sprinkler));
            if (!allow_override) {
                out.false_alarm.likely_false_alarm = true;
                out.false_alarm.false_alarm_probability = 0.68;
                out.false_alarm.reason =
                    (sole == UniversalSensorType::ManualSwitch)
                        ? FalseAlarmReason::UnconfirmedManualTest
                        : FalseAlarmReason::SingleSensorSpikeWithoutCorroboration;
                fused_prob = std::min(fused_prob, config_.single_sensor_probability_cap);
            }
        } else if (bucket.had_prior_elevated_hazard && positive_mods.empty() && fused_prob < 0.25) {
            out.false_alarm.likely_false_alarm = false;
            out.false_alarm.false_alarm_probability = 0.05;
            out.false_alarm.reason = FalseAlarmReason::TransientBurstCleared;
        }
    }

    if (out.false_alarm.likely_false_alarm) {
        false_alarms_flagged_.fetch_add(1U, std::memory_order_relaxed);
    }

    // Aggregate reliability, confidence, quality, and uncertainty
    double total_rw = 0.0;
    double avg_rel = 0.0;
    for (const auto& it : items) {
        total_rw += it.raw_weight;
        avg_rel += it.reliability;
    }
    avg_rel = items.empty() ? 0.0 : clamp01(avg_rel / static_cast<double>(items.size()));
    const double coverage = clamp01(1.0 - out.missing_data.missing_ratio);

    out.probability = clamp01(fused_prob);
    out.reliability = clamp01(avg_rel * (0.45 + 0.55 * coverage) *
                              (1.0 - 0.45 * out.conflict.conflict_score));

    // Epistemic uncertainty reflects missing data, low sample count, and inter-sensor conflict.
    const double count_factor =
        clamp01(1.0 / (1.0 + 0.8 * static_cast<double>(fresh_valid_cnt)));
    out.uncertainty.epistemic_uncertainty =
        clamp01(0.40 * out.missing_data.missing_ratio + 0.35 * out.conflict.conflict_score +
                0.25 * count_factor);
    // Aleatoric uncertainty combines weighted sensor disagreement variance and entropy near 0.5.
    out.conflict.shannon_entropy = binary_entropy(out.probability);
    out.uncertainty.aleatoric_uncertainty =
        clamp01(0.55 * weighted_std + 0.45 * (1.0 - avg_rel));
    out.uncertainty.total_uncertainty = clamp01(std::sqrt(
        out.uncertainty.epistemic_uncertainty * out.uncertainty.epistemic_uncertainty +
        out.uncertainty.aleatoric_uncertainty * out.uncertainty.aleatoric_uncertainty));

    const double half_band = 0.5 * out.uncertainty.total_uncertainty;
    out.uncertainty.credible_interval_low = clamp01(out.probability - half_band);
    out.uncertainty.credible_interval_high = clamp01(out.probability + half_band);

    // Confidence scales decisiveness away from 0.5 penalized by uncertainty & false-alarm flags.
    const double decisiveness = std::abs(out.probability - 0.5) * 2.0;
    out.confidence = clamp01((0.35 + 0.65 * decisiveness) *
                             (1.0 - 0.55 * out.uncertainty.total_uncertainty) *
                             (out.false_alarm.likely_false_alarm ? 0.45 : 1.0));

    if (fresh_valid_cnt == 0U) {
        out.quality = FusionQualityLevel::InsufficientEvidence;
    } else if (out.conflict.has_conflict || out.uncertainty.total_uncertainty > 0.65) {
        out.quality = FusionQualityLevel::Uncertain;
    } else if (out.reliability >= 0.72 && !out.missing_data.degraded_mode) {
        out.quality = FusionQualityLevel::High;
    } else if (out.reliability >= 0.45) {
        out.quality = FusionQualityLevel::Medium;
    } else {
        out.quality = FusionQualityLevel::Low;
    }

    if (out.missing_data.degraded_mode) {
        degraded_assessments_.fetch_add(1U, std::memory_order_relaxed);
    }

    out.active = (out.probability >= config_.activation_threshold &&
                  !out.false_alarm.likely_false_alarm);
    if (out.active && out.probability >= 0.80) {
        out.recommended_priority = events::EventPriority::Critical;
    } else if (out.active || out.conflict.has_conflict) {
        out.recommended_priority = events::EventPriority::High;
    } else {
        out.recommended_priority = events::EventPriority::Normal;
    }

    // Populate normalized source attributions summing weight to ~1.0 when total_rw > 0.
    out.source_attributions.reserve(items.size());
    for (const auto& it : items) {
        FusedSourceAttribution sa;
        sa.sensor_id = it.id;
        sa.sensor_type = it.type;
        sa.weight = total_rw > 1e-9 ? (it.raw_weight / total_rw) : 0.0;
        sa.evidence_probability = it.prob;
        sa.reliability = it.reliability;
        sa.disagreement_score = std::abs(it.prob - out.probability);
        sa.is_stale = it.stale;
        sa.is_outlier = it.outlier;
        sa.health = it.health;
        sa.quality = it.quality;
        sa.last_sample_at = it.ts;
        sa.note = it.outlier ? "Downweighted outlier"
                             : (it.stale ? "Stale/decayed reading" : "Contributed");
        out.source_attributions.push_back(std::move(sa));
    }

    out.conflict.summary =
        out.conflict.has_conflict
            ? ("Resolved divergence via " + std::string(to_string(config_.conflict_strategy)))
            : "Consensus within bounds";
    out.false_alarm.summary =
        out.false_alarm.likely_false_alarm
            ? to_string(out.false_alarm.reason)
            : "No false alarm pattern detected";

    std::ostringstream oss;
    oss << std::fixed;
    oss.precision(3);
    oss << to_string(hypothesis) << ": p=" << out.probability
        << " conf=" << out.confidence << " rel=" << out.reliability
        << " quality=" << to_string(out.quality);
    out.summary = oss.str();
    return out;
}

} // namespace firevision::sensors
