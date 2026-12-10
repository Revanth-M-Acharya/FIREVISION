#ifndef FIREVISION_SENSORS_SENSOR_VALIDATION_HPP
#define FIREVISION_SENSORS_SENSOR_VALIDATION_HPP

#include <string>
#include <vector>

#include "firevision/sensors/sensor_types.hpp"
#include "firevision/validation/validation.hpp"

namespace firevision::sensors {

struct SensorValidationIssue {
    std::string code{};
    std::string path{};
    std::string rule{};
    std::string expected{};
    std::string actual{};

    [[nodiscard]] bool operator==(const SensorValidationIssue& other) const noexcept;
};

struct SensorValidationSummary {
    validation::ValidationReport report{};
    std::vector<SensorValidationIssue> issues{};

    [[nodiscard]] bool is_valid() const noexcept { return report.is_valid() && issues.empty(); }
    [[nodiscard]] std::string format_errors() const;
};

class SensorValidator final : public validation::Validator<UniversalSensorDescriptor> {
public:
    void add_rule(const validation::ValidationRule<UniversalSensorDescriptor>& rule) override;

    [[nodiscard]] validation::ValidationReport validate(
        const UniversalSensorDescriptor& subject,
        const validation::ValidationContext& context) const override;

    [[nodiscard]] SensorValidationSummary validate_descriptor(
        const UniversalSensorDescriptor& descriptor) const;

    [[nodiscard]] SensorValidationSummary validate_calibration(
        const SensorCalibration& calibration) const;

    [[nodiscard]] SensorValidationSummary validate_sample(
        const SensorSample& sample,
        const UniversalSensorDescriptor& owner_descriptor) const;

private:
    std::vector<const validation::ValidationRule<UniversalSensorDescriptor>*> custom_rules_;
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_SENSOR_VALIDATION_HPP
