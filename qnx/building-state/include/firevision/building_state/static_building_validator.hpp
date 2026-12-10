#ifndef FIREVISION_BUILDING_STATE_STATIC_BUILDING_VALIDATOR_HPP
#define FIREVISION_BUILDING_STATE_STATIC_BUILDING_VALIDATOR_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "firevision/building_state/building_graph.hpp"
#include "firevision/building_state/building_identity.hpp"
#include "firevision/building_state/floor_model.hpp"
#include "firevision/building_state/infrastructure_model.hpp"
#include "firevision/building_state/room_model.hpp"
#include "firevision/building_state/zone_model.hpp"
#include "firevision/errors/errors.hpp"
#include "firevision/validation/validation.hpp"

namespace firevision::building_state {

enum class DiagnosticSeverity : std::uint8_t {
    Warning = 0U,
    Error = 1U
};

struct StaticValidationIssue {
    std::string code{};
    DiagnosticSeverity severity{DiagnosticSeverity::Error};
    std::string component{};
    std::string rule{};
    std::string message{};

    [[nodiscard]] bool operator==(const StaticValidationIssue& other) const noexcept {
        return code == other.code && severity == other.severity &&
               component == other.component && rule == other.rule &&
               message == other.message;
    }
};

struct StaticValidationReport {
    validation::ValidationReport raw_report{};
    std::vector<StaticValidationIssue> issues{};

    [[nodiscard]] bool is_valid() const noexcept;
    [[nodiscard]] std::size_t error_count() const noexcept;
    [[nodiscard]] std::size_t warning_count() const noexcept;
    [[nodiscard]] std::string format_errors() const;
    void throw_if_invalid() const;
};

/**
 * @brief Complete static Building Digital Model aggregate (Phase 2.1.1-2.1.6).
 */
struct StaticBuildingModel {
    BuildingIdentity identity{};
    FloorCollection floors{};
    RoomCollection rooms{};
    InfrastructureCollection infrastructure{};
    ZoneCollection zones{};
};

/**
 * @brief Whole-building static validator composing existing sub-validators and cross-entity invariants.
 * @note Never modifies or repairs input; collects all safely discoverable issues deterministically.
 */
class StaticBuildingValidator {
public:
    [[nodiscard]] StaticValidationReport validate(
        const StaticBuildingModel& model,
        const validation::ValidationContext& context) const;
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_STATIC_BUILDING_VALIDATOR_HPP
