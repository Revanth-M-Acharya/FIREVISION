#include "firevision/sensors/sensor_validation.hpp"

#include <cmath>
#include <sstream>

namespace firevision::sensors {

namespace {

bool is_finite_point3d(const geometry::Point3D& pt) noexcept {
    return std::isfinite(pt.x) && std::isfinite(pt.y) && std::isfinite(pt.z);
}

void record_check(SensorValidationSummary& summary,
                  bool ok,
                  const std::string& code,
                  const std::string& path,
                  const std::string& rule,
                  const std::string& expected,
                  const std::string& actual) {
    summary.report.add(validation::ValidationResult{
        ok, rule,
        ok ? "ok" : ("path=" + path + " | expected " + expected + " | actual=" + actual)});
    if (!ok) {
        summary.issues.push_back(SensorValidationIssue{code, path, rule, expected, actual});
    }
}

} // namespace

bool SensorValidationIssue::operator==(const SensorValidationIssue& other) const noexcept {
    return code == other.code && path == other.path && rule == other.rule &&
           expected == other.expected && actual == other.actual;
}

std::string SensorValidationSummary::format_errors() const {
    std::ostringstream oss;
    for (std::size_t i = 0U; i < issues.size(); ++i) {
        if (i > 0U) {
            oss << '\n';
        }
        const auto& iss = issues[i];
        oss << "  [" << (i + 1U) << "] code=" << iss.code << " | path=" << iss.path
            << " | rule=" << iss.rule << " | expected=" << iss.expected
            << " | actual=" << iss.actual;
    }
    return oss.str();
}

void SensorValidator::add_rule(
    const validation::ValidationRule<UniversalSensorDescriptor>& rule) {
    custom_rules_.push_back(&rule);
}

validation::ValidationReport SensorValidator::validate(
    const UniversalSensorDescriptor& subject,
    const validation::ValidationContext& context) const {
    SensorValidationSummary sum = validate_descriptor(subject);
    for (const auto* rule : custom_rules_) {
        if (rule != nullptr) {
            sum.report.add(rule->evaluate(subject, context));
        }
    }
    return sum.report;
}

SensorValidationSummary SensorValidator::validate_descriptor(
    const UniversalSensorDescriptor& d) const {
    SensorValidationSummary out;

    record_check(out, d.id.is_valid(), "SENS-001", "sensor.id", "SensorIdValid", "id > 0",
                 std::to_string(d.id.value()));

    record_check(out, d.type != UniversalSensorType::Unspecified, "SENS-002", "sensor.type",
                 "SensorTypeSpecified", "supported UniversalSensorType", to_string(d.type));

    const bool name_ok =
        !d.metadata.name.empty() && d.metadata.name.size() <= kMaxSensorMetadataBytes;
    record_check(out, name_ok, "SENS-003", "sensor.metadata.name", "SensorNameValid",
                 "length in [1, 128]", std::to_string(d.metadata.name.size()));

    record_check(out, d.metadata.sampling_period_ms >= 10U && d.metadata.sampling_period_ms <= 3600000U,
                 "SENS-004", "sensor.metadata.sampling_period_ms", "SamplingPeriodBounded",
                 "[10, 3600000] ms", std::to_string(d.metadata.sampling_period_ms));

    record_check(out, is_finite_point3d(d.location.position) &&
                          std::isfinite(d.location.orientation_yaw_deg) &&
                          std::isfinite(d.location.orientation_pitch_deg),
                 "SENS-005", "sensor.location", "SensorLocationFinite",
                 "finite 3D position and orientation", "non-finite coordinate");

    const bool mapping_ok = d.building_mapping.building_id.is_valid() &&
                            d.building_mapping.floor_id.is_valid();
    record_check(out, mapping_ok, "SENS-006", "sensor.building_mapping", "SensorBuildingMapped",
                 "building_id > 0 and floor_id > 0",
                 "building_id=" + std::to_string(d.building_mapping.building_id.value()) +
                     ", floor_id=" + std::to_string(d.building_mapping.floor_id.value()));

    const SensorValidationSummary cal_sum = validate_calibration(d.calibration);
    for (const auto& r : cal_sum.report.results()) {
        if (!r.valid) {
            out.report.add(r);
        }
    }
    for (const auto& iss : cal_sum.issues) {
        out.issues.push_back(iss);
    }

    const bool conf_ok =
        std::isfinite(d.confidence) && d.confidence >= 0.0 && d.confidence <= 1.0;
    record_check(out, conf_ok, "SENS-007", "sensor.confidence", "SensorConfidenceBounded",
                 "[0.0, 1.0]", std::to_string(d.confidence));

    const bool owner_ok = !d.owner.component.empty();
    record_check(out, owner_ok, "SENS-008", "sensor.owner.component", "SensorOwnerSpecified",
                 "non-empty owner.component",
                 d.owner.component.empty() ? "(empty)" : d.owner.component);

    record_check(out, d.max_reading_age.count() > 0, "SENS-009", "sensor.max_reading_age",
                 "MaxReadingAgePositive", "> 0 ms", std::to_string(d.max_reading_age.count()));

    return out;
}

SensorValidationSummary SensorValidator::validate_calibration(
    const SensorCalibration& cal) const {
    SensorValidationSummary out;

    record_check(out, !cal.calibration_id.empty() && cal.calibration_id.size() <= kMaxSensorMetadataBytes,
                 "CAL-001", "sensor.calibration.calibration_id", "CalibrationIdValid",
                 "length in [1, 128]", std::to_string(cal.calibration_id.size()));

    record_check(out, std::isfinite(cal.gain) && cal.gain != 0.0, "CAL-002",
                 "sensor.calibration.gain", "CalibrationGainNonZero", "finite != 0.0",
                 std::to_string(cal.gain));

    record_check(out, std::isfinite(cal.offset), "CAL-003", "sensor.calibration.offset",
                 "CalibrationOffsetFinite", "finite", std::to_string(cal.offset));

    record_check(out, std::isfinite(cal.min_valid_value) && std::isfinite(cal.max_valid_value) &&
                          cal.min_valid_value <= cal.max_valid_value,
                 "CAL-004", "sensor.calibration.bounds", "CalibrationBoundsValid",
                 "finite min <= max",
                 "[" + std::to_string(cal.min_valid_value) + ", " +
                     std::to_string(cal.max_valid_value) + "]");

    return out;
}

SensorValidationSummary SensorValidator::validate_sample(
    const SensorSample& sample,
    const UniversalSensorDescriptor& owner_descriptor) const {
    SensorValidationSummary out;

    record_check(out, sample.sensor_id == owner_descriptor.id, "SMP-001", "sample.sensor_id",
                 "SampleMatchesSensorId", std::to_string(owner_descriptor.id.value()),
                 std::to_string(sample.sensor_id.value()));

    record_check(out, sample.sequence > 0U, "SMP-002", "sample.sequence",
                 "SampleSequencePositive", "> 0", std::to_string(sample.sequence));

    record_check(out, std::isfinite(sample.raw_value), "SMP-003", "sample.raw_value",
                 "SampleRawValueFinite", "finite", std::to_string(sample.raw_value));

    record_check(out, std::isfinite(sample.confidence) &&
                          sample.confidence >= 0.0 && sample.confidence <= 1.0,
                 "SMP-004", "sample.confidence", "SampleConfidenceBounded", "[0.0, 1.0]",
                 std::to_string(sample.confidence));

    return out;
}

} // namespace firevision::sensors
