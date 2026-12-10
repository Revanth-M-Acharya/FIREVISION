#include "firevision/sensors/sensor_factory.hpp"

#include "firevision/sensors/sensor_validation.hpp"

namespace firevision::sensors {

core::Result<UniversalSensorDescriptor> SensorFactory::build_descriptor(
    const SensorCreationSpec& spec,
    const time::Timestamp& now) const {
    if (spec.type == UniversalSensorType::Unspecified) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "SensorCreationSpec type must be specified");
    }

    const SensorCapabilities caps = default_capabilities_for(spec.type);
    UniversalSensorDescriptor desc;
    desc.id = spec.id;
    desc.type = spec.type;
    desc.capabilities = caps;
    desc.metadata = spec.metadata;
    if (desc.metadata.name.empty() && spec.id.is_valid()) {
        desc.metadata.name = std::string(to_string(spec.type)) + "-" + std::to_string(spec.id.value());
    }
    desc.location = spec.location;
    desc.building_mapping = spec.building_mapping;
    desc.calibration = spec.calibration;
    if (spec.use_default_calibration_if_unconfigured && !spec.calibration.calibrated) {
        desc.calibration.calibrated = true;
        desc.calibration.min_valid_value = caps.default_min_value;
        desc.calibration.max_valid_value = caps.default_max_value;
        desc.calibration.calibrated_at = now;
        const auto ttl_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                desc.calibration.calibration_ttl)
                                .count();
        desc.calibration.expires_at = time::Timestamp(
            now.nanoseconds() + static_cast<std::uint64_t>(ttl_ns > 0 ? ttl_ns : 0),
            now.domain());
    }
    desc.status = spec.initial_status;
    desc.health = spec.initial_health;
    desc.confidence = spec.initial_confidence;
    desc.quality = SensorDataQuality::Unknown;
    desc.created_at = now;
    desc.updated_at = now;
    desc.max_reading_age =
        spec.max_reading_age.count() > 0 ? spec.max_reading_age : caps.default_max_age;
    desc.owner = spec.owner;
    if (desc.owner.component.empty()) {
        desc.owner.component = "UniversalSensorFramework";
    }

    const SensorValidator validator;
    const SensorValidationSummary val_sum = validator.validate_descriptor(desc);
    if (!val_sum.is_valid()) {
        return core::Status::failure(
            core::ErrorCode::ConfigValidationFailed,
            "Sensor descriptor validation failed:\n" + val_sum.format_errors());
    }
    return desc;
}

core::Result<std::shared_ptr<ISensor>> SensorFactory::create(
    const SensorCreationSpec& spec,
    const time::Timestamp& now) const {
    const auto desc_res = build_descriptor(spec, now);
    if (!desc_res.ok()) {
        return desc_res.status();
    }

    CreatorFn custom_fn;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = custom_creators_.find(spec.type);
        if (it != custom_creators_.end()) {
            custom_fn = it->second;
        }
    }
    if (custom_fn) {
        return custom_fn(desc_res.value());
    }

    return std::static_pointer_cast<ISensor>(std::make_shared<ManagedSensor>(desc_res.value()));
}

core::Status SensorFactory::register_custom_creator(UniversalSensorType type, CreatorFn creator) {
    if (type == UniversalSensorType::Unspecified || !creator) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Custom sensor creator requires valid type and callable");
    }
    std::lock_guard<std::mutex> lock(mutex_);
    custom_creators_[type] = std::move(creator);
    return core::Status::success();
}

bool SensorFactory::has_custom_creator(UniversalSensorType type) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return custom_creators_.find(type) != custom_creators_.end();
}

} // namespace firevision::sensors
