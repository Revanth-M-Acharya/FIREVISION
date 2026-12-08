#ifndef FIREVISION_VALIDATION_VALIDATION_HPP
#define FIREVISION_VALIDATION_VALIDATION_HPP

#include <stdexcept>
#include <string>
#include <vector>

#include "firevision/errors/errors.hpp"

namespace firevision::validation {

struct ValidationContext {
    std::string component{};
    std::string target_name{};
};

struct ValidationResult {
    bool valid{true};
    std::string rule_name{};
    std::string message{};
};

class ValidationReport {
public:
    void add(ValidationResult result) {
        if (!result.valid) {
            all_valid_ = false;
        }
        results_.push_back(std::move(result));
    }

    [[nodiscard]] bool is_valid() const noexcept { return all_valid_; }
    [[nodiscard]] const std::vector<ValidationResult>& results() const noexcept { return results_; }

private:
    bool all_valid_{true};
    std::vector<ValidationResult> results_;
};

class ValidationException final : public std::runtime_error {
public:
    explicit ValidationException(ValidationReport report)
        : std::runtime_error("Validation failed"), report_(std::move(report)) {}

    [[nodiscard]] const ValidationReport& report() const noexcept { return report_; }

private:
    ValidationReport report_;
};

template <typename T>
class ValidationRule {
public:
    virtual ~ValidationRule() = default;
    [[nodiscard]] virtual std::string name() const = 0;
    [[nodiscard]] virtual ValidationResult evaluate(const T& subject,
                                                    const ValidationContext& context) const = 0;
};

template <typename T>
class Validator {
public:
    virtual ~Validator() = default;
    virtual void add_rule(const ValidationRule<T>& rule) = 0;
    [[nodiscard]] virtual ValidationReport validate(const T& subject,
                                                    const ValidationContext& context) const = 0;
};

} // namespace firevision::validation

#endif // FIREVISION_VALIDATION_VALIDATION_HPP
