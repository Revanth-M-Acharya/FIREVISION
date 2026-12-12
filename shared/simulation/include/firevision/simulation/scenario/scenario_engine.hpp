#ifndef FIREVISION_SIMULATION_SCENARIO_SCENARIO_ENGINE_HPP
#define FIREVISION_SIMULATION_SCENARIO_SCENARIO_ENGINE_HPP

#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/digital_twin/rendering/building_renderer.hpp"
#include "firevision/simulation/scenario/scenario_types.hpp"
#include "firevision/time/time_sync.hpp"

namespace firevision::simulation {

class ScenarioValidator final {
public:
    [[nodiscard]] static ScenarioValidationReport validate(const ScenarioDefinition& def);
};

class ScenarioCatalog final {
public:
    [[nodiscard]] static ScenarioDefinition create_preset(
        ScenarioPresetKind preset,
        std::uint64_t seed = 42ULL);

    [[nodiscard]] static std::vector<ScenarioPresetKind> all_presets();
};

class ScenarioCodec final {
public:
    [[nodiscard]] static std::vector<std::uint8_t> serialize_binary(
        const ScenarioDefinition& def);
    [[nodiscard]] static core::Result<ScenarioDefinition> deserialize_binary(
        const std::vector<std::uint8_t>& bytes);
    [[nodiscard]] static std::string to_json(const ScenarioDefinition& def);
    [[nodiscard]] static core::Status save_binary_file(
        const ScenarioDefinition& def,
        const std::string& file_path);
    [[nodiscard]] static core::Result<ScenarioDefinition> load_binary_file(
        const std::string& file_path);
};

// Single-Owner Scenario Registry, Lifecycle & Outcome Evaluator (Phase 5.1).
class ScenarioEngine final {
public:
    explicit ScenarioEngine(std::string engine_id = "sim-scenario-engine");
    ~ScenarioEngine() = default;

    ScenarioEngine(const ScenarioEngine&) = delete;
    ScenarioEngine& operator=(const ScenarioEngine&) = delete;

    void load_builtin_catalog(std::uint64_t seed = 42ULL);
    [[nodiscard]] core::Result<ScenarioValidationReport> register_scenario(ScenarioDefinition def);
    [[nodiscard]] core::Status activate_scenario(std::uint64_t scenario_id);
    [[nodiscard]] core::Status activate_preset(ScenarioPresetKind preset,
                                                 std::uint64_t seed = 42ULL);
    void reset_active_scenario();
    void step_clock(double dt_seconds);

    [[nodiscard]] ScenarioOutcomeEvaluation evaluate_outcomes(
        const ScenarioOutcomeInputs& inputs);

    [[nodiscard]] core::Result<digital_twin::BuildingGeometryInput> build_active_building_geometry()
        const;

    [[nodiscard]] std::optional<ScenarioDefinition> active_scenario() const;
    [[nodiscard]] std::optional<ScenarioDefinition> find_scenario(std::uint64_t scenario_id) const;
    [[nodiscard]] std::vector<std::uint64_t> registered_ids() const;
    [[nodiscard]] ScenarioExecutionStatus execution_status() const noexcept;
    [[nodiscard]] time::Timestamp simulation_time() const noexcept;
    [[nodiscard]] double elapsed_seconds() const noexcept;

private:
    std::string id_;
    mutable std::mutex mutex_{};
    std::map<std::uint64_t, ScenarioDefinition> catalog_{};
    std::optional<std::uint64_t> active_id_{};
    ScenarioExecutionStatus status_{ScenarioExecutionStatus::Idle};
    time::SimulationClock sim_clock_{"sim-scenario-clock", 0ULL, time::ClockDomain::Steady};
    std::uint64_t start_time_ns_{0ULL};
};

} // namespace firevision::simulation

#endif // FIREVISION_SIMULATION_SCENARIO_SCENARIO_ENGINE_HPP
