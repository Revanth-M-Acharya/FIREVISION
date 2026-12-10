#include "firevision/sensors/sensor_interface.hpp"

#include <algorithm>
#include <cmath>

namespace firevision::sensors {

bool SensorLifecycle::can_transition(SensorOperationalStatus from,
                                     SensorOperationalStatus to) noexcept {
    if (from == to) {
        return true;
    }
    if (from == SensorOperationalStatus::Decommissioned) {
        return false;
    }
    switch (from) {
        case SensorOperationalStatus::Provisioned:
            return to == SensorOperationalStatus::Initializing ||
                   to == SensorOperationalStatus::Active ||
                   to == SensorOperationalStatus::Standby ||
                   to == SensorOperationalStatus::Decommissioned;
        case SensorOperationalStatus::Initializing:
            return to == SensorOperationalStatus::Active ||
                   to == SensorOperationalStatus::Standby ||
                   to == SensorOperationalStatus::Maintenance ||
                   to == SensorOperationalStatus::Faulted ||
                   to == SensorOperationalStatus::Decommissioned;
        case SensorOperationalStatus::Active:
            return to == SensorOperationalStatus::Standby ||
                   to == SensorOperationalStatus::Maintenance ||
                   to == SensorOperationalStatus::Faulted ||
                   to == SensorOperationalStatus::Decommissioned;
        case SensorOperationalStatus::Standby:
            return to == SensorOperationalStatus::Active ||
                   to == SensorOperationalStatus::Maintenance ||
                   to == SensorOperationalStatus::Faulted ||
                   to == SensorOperationalStatus::Decommissioned;
        case SensorOperationalStatus::Maintenance:
            return to == SensorOperationalStatus::Initializing ||
                   to == SensorOperationalStatus::Active ||
                   to == SensorOperationalStatus::Standby ||
                   to == SensorOperationalStatus::Faulted ||
                   to == SensorOperationalStatus::Decommissioned;
        case SensorOperationalStatus::Faulted:
            return to == SensorOperationalStatus::Initializing ||
                   to == SensorOperationalStatus::Maintenance ||
                   to == SensorOperationalStatus::Active ||
                   to == SensorOperationalStatus::Decommissioned;
        case SensorOperationalStatus::Decommissioned:
            return false;
    }
    return false;
}

ManagedSensor::ManagedSensor(UniversalSensorDescriptor initial_descriptor, std::size_t max_history)
    : descriptor_(std::move(initial_descriptor)),
      max_history_(max_history == 0U ? 1U : max_history) {
    if (descriptor_.capabilities.category == SensorCategory::Unknown &&
        descriptor_.type != UniversalSensorType::Unspecified) {
        descriptor_.capabilities = default_capabilities_for(descriptor_.type);
    }
}

domain::ids::SensorId ManagedSensor::id() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return descriptor_.id;
}

UniversalSensorType ManagedSensor::type() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return descriptor_.type;
}

UniversalSensorDescriptor ManagedSensor::descriptor() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return descriptor_;
}

std::optional<SensorSample> ManagedSensor::latest_sample() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (history_.empty()) {
        return std::nullopt;
    }
    return history_.back();
}

std::vector<SensorSample> ManagedSensor::recent_samples() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return std::vector<SensorSample>(history_.begin(), history_.end());
}

SensorOperationalStatus ManagedSensor::status() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return descriptor_.status;
}

SensorHealth ManagedSensor::health() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return descriptor_.health;
}

double ManagedSensor::confidence() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return descriptor_.confidence;
}

SensorDataQuality ManagedSensor::quality() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return descriptor_.quality;
}

SensorRuntimeStatistics ManagedSensor::statistics() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return descriptor_.statistics;
}

core::Status ManagedSensor::transition_to(SensorOperationalStatus target,
                                            const time::Timestamp& now) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!SensorLifecycle::can_transition(descriptor_.status, target)) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument,
            std::string("Invalid sensor lifecycle transition from ") +
                to_string(descriptor_.status) + " to " + to_string(target));
    }
    descriptor_.status = target;
    descriptor_.updated_at = now;
    if (target == SensorOperationalStatus::Faulted) {
        descriptor_.health = SensorHealth::Faulted;
        ++descriptor_.statistics.fault_count;
        descriptor_.confidence = 0.0;
    } else if (target == SensorOperationalStatus::Decommissioned) {
        descriptor_.health = SensorHealth::Offline;
        descriptor_.confidence = 0.0;
    } else if (target == SensorOperationalStatus::Active &&
               descriptor_.health == SensorHealth::Unknown) {
        descriptor_.health = descriptor_.calibration.is_expired_at(now)
                                 ? SensorHealth::Uncalibrated
                                 : SensorHealth::Healthy;
    }
    return core::Status::success();
}

core::Status ManagedSensor::update_health(SensorHealth new_health, const time::Timestamp& now) {
    std::lock_guard<std::mutex> lock(mutex_);
    descriptor_.health = new_health;
    descriptor_.updated_at = now;
    if (new_health == SensorHealth::Faulted) {
        ++descriptor_.statistics.fault_count;
        descriptor_.confidence = 0.0;
    } else if (new_health == SensorHealth::Offline || new_health == SensorHealth::Tampered) {
        descriptor_.confidence = 0.0;
    } else if (new_health == SensorHealth::Degraded || new_health == SensorHealth::Uncalibrated) {
        descriptor_.confidence = std::min(descriptor_.confidence, 0.5);
    }
    return core::Status::success();
}

core::Status ManagedSensor::apply_calibration(const SensorCalibration& calibration,
                                                const time::Timestamp& now) {
    if (calibration.calibration_id.empty() || !std::isfinite(calibration.gain) ||
        !std::isfinite(calibration.offset) || !std::isfinite(calibration.min_valid_value) ||
        !std::isfinite(calibration.max_valid_value) ||
        calibration.min_valid_value > calibration.max_valid_value || calibration.gain == 0.0) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid sensor calibration parameters");
    }

    std::lock_guard<std::mutex> lock(mutex_);
    descriptor_.calibration = calibration;
    descriptor_.updated_at = now;
    if (descriptor_.calibration.is_expired_at(now)) {
        descriptor_.health = SensorHealth::Uncalibrated;
        descriptor_.quality = SensorDataQuality::CalibrationExpired;
    } else if (descriptor_.health == SensorHealth::Uncalibrated ||
               descriptor_.health == SensorHealth::Unknown) {
        descriptor_.health = SensorHealth::Healthy;
    }
    return core::Status::success();
}

core::Result<SensorSample> ManagedSensor::ingest_sample(SensorSample sample,
                                                        const time::Timestamp& now) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (descriptor_.status == SensorOperationalStatus::Decommissioned) {
        ++descriptor_.statistics.samples_rejected;
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Cannot ingest sample on decommissioned sensor");
    }
    if (sample.sensor_id != descriptor_.id) {
        ++descriptor_.statistics.samples_rejected;
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Sample sensor_id does not match sensor descriptor id");
    }
    if (sample.type != UniversalSensorType::Unspecified && sample.type != descriptor_.type) {
        ++descriptor_.statistics.samples_rejected;
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Sample sensor type mismatch");
    }
    sample.type = descriptor_.type;
    if (sample.payload_kind == SensorPayloadKind::Unspecified) {
        sample.payload_kind = descriptor_.capabilities.payload_kind;
    }
    if (sample.unit_symbol.empty()) {
        sample.unit_symbol = descriptor_.capabilities.unit_symbol;
    }
    if (sample.sequence == 0U ||
        (descriptor_.statistics.samples_accepted > 0U &&
         sample.sequence <= descriptor_.statistics.last_sequence)) {
        ++descriptor_.statistics.samples_rejected;
        ++descriptor_.statistics.duplicate_sequence_count;
        return core::Status::failure(core::ErrorCode::AlreadyExists,
                                     "Non-monotonic or duplicate sensor sample sequence");
    }
    if (sample.receive_time.nanoseconds() == 0U) {
        sample.receive_time = now;
    }

    const std::int64_t age_ns = now.elapsed_since(sample.event_time).nanoseconds();
    const std::uint64_t latency_ns =
        (age_ns > 0) ? static_cast<std::uint64_t>(age_ns) : 0ULL;

    sample.calibrated_value = descriptor_.calibration.apply(sample.raw_value);
    if (sample.calibration_id.empty()) {
        sample.calibration_id = descriptor_.calibration.calibration_id;
    }

    const std::int64_t max_age_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(descriptor_.max_reading_age).count();
    const bool is_stale = max_age_ns > 0 && age_ns > max_age_ns;
    const bool cal_expired = descriptor_.calibration.is_expired_at(now);
    const bool in_range =
        (sample.payload_kind == SensorPayloadKind::BinaryState)
            ? true
            : descriptor_.calibration.is_in_range(sample.calibrated_value);

    double computed_conf =
        std::clamp(std::isfinite(sample.confidence) ? sample.confidence : 0.0, 0.0, 1.0);
    if (sample.simulated) {
        sample.quality = SensorDataQuality::Simulated;
    } else if (!in_range) {
        sample.quality = SensorDataQuality::OutOfRange;
        computed_conf *= 0.25;
    } else if (cal_expired) {
        sample.quality = SensorDataQuality::CalibrationExpired;
        computed_conf *= 0.50;
    } else if (is_stale) {
        sample.quality = SensorDataQuality::Stale;
        ++descriptor_.statistics.stale_count;
        computed_conf *= 0.60;
    } else if (sample.quality == SensorDataQuality::Suspect) {
        computed_conf *= 0.75;
    } else {
        sample.quality = SensorDataQuality::Good;
    }

    if (descriptor_.health == SensorHealth::Faulted ||
        descriptor_.health == SensorHealth::Tampered ||
        descriptor_.health == SensorHealth::Offline) {
        computed_conf = 0.0;
    } else if (cal_expired) {
        descriptor_.health = SensorHealth::Uncalibrated;
    } else if (!in_range || is_stale) {
        descriptor_.health = SensorHealth::Degraded;
    } else if (descriptor_.status == SensorOperationalStatus::Active) {
        descriptor_.health = SensorHealth::Healthy;
    }

    sample.confidence = computed_conf;
    descriptor_.confidence = computed_conf;
    descriptor_.quality = sample.quality;
    descriptor_.last_sample_at = sample.event_time;
    descriptor_.updated_at = now;
    descriptor_.statistics.record_sample(sample.sequence, latency_ns, in_range);

    if (history_.size() >= max_history_) {
        history_.pop_front();
    }
    history_.push_back(sample);
    return sample;
}

SensorHealth ManagedSensor::evaluate_watchdog(const time::Timestamp& now) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (descriptor_.status == SensorOperationalStatus::Decommissioned ||
        descriptor_.status == SensorOperationalStatus::Maintenance ||
        descriptor_.status == SensorOperationalStatus::Standby) {
        return descriptor_.health;
    }
    if (descriptor_.calibration.is_expired_at(now) &&
        descriptor_.health != SensorHealth::Faulted &&
        descriptor_.health != SensorHealth::Offline) {
        descriptor_.health = SensorHealth::Uncalibrated;
        descriptor_.quality = SensorDataQuality::CalibrationExpired;
        descriptor_.confidence = std::min(descriptor_.confidence, 0.5);
    }
    const std::int64_t max_age_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(descriptor_.max_reading_age).count();
    if (descriptor_.last_sample_at.nanoseconds() > 0U && max_age_ns > 0) {
        const std::int64_t silent_ns = now.elapsed_since(descriptor_.last_sample_at).nanoseconds();
        if (silent_ns > max_age_ns * 2) {
            descriptor_.health = SensorHealth::Offline;
            descriptor_.quality = SensorDataQuality::Stale;
            descriptor_.confidence = 0.0;
            ++descriptor_.statistics.stale_count;
        } else if (silent_ns > max_age_ns &&
                   descriptor_.health == SensorHealth::Healthy) {
            descriptor_.health = SensorHealth::Degraded;
            descriptor_.quality = SensorDataQuality::Stale;
            descriptor_.confidence = std::min(descriptor_.confidence, 0.5);
        }
    }
    descriptor_.updated_at = now;
    return descriptor_.health;
}

void ManagedSensor::record_event_published() noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    ++descriptor_.statistics.events_published;
}

} // namespace firevision::sensors
