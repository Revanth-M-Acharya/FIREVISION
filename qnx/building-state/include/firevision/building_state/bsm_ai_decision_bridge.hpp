#ifndef FIREVISION_BUILDING_STATE_BSM_AI_DECISION_BRIDGE_HPP
#define FIREVISION_BUILDING_STATE_BSM_AI_DECISION_BRIDGE_HPP

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>

#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/core/status.hpp"
#include "firevision/sensors/ai_decision_engine.hpp"
#include "firevision/sensors/ai_decision_types.hpp"

namespace firevision::building_state {

class BsmAiDecisionBridge final : public sensors::IAiDecisionSink {
public:
    explicit BsmAiDecisionBridge(WorldStateManager& world_manager,
                                 std::string bridge_id = "bsm-ai-decision-bridge");

    BsmAiDecisionBridge(const BsmAiDecisionBridge&) = delete;
    BsmAiDecisionBridge& operator=(const BsmAiDecisionBridge&) = delete;

    std::size_t seed_topology(sensors::AiDecisionEngine& engine) const;

    [[nodiscard]] std::string sink_name() const override { return bridge_id_; }
    [[nodiscard]] core::Status on_decision_plan_updated(
        const sensors::BuildingDecisionPlan& plan) override;

    [[nodiscard]] std::optional<sensors::BuildingDecisionPlan> latest_plan() const;
    [[nodiscard]] std::uint64_t synced_count() const noexcept;
    [[nodiscard]] std::uint64_t blocked_doors_reflected() const noexcept;
    [[nodiscard]] std::uint64_t isolated_doors_reflected() const noexcept;
    [[nodiscard]] std::uint64_t failed_count() const noexcept;

private:
    WorldStateManager& world_manager_;
    std::string bridge_id_;
    mutable std::mutex mutex_{};
    std::optional<sensors::BuildingDecisionPlan> latest_plan_{};
    std::uint64_t next_seq_{1U};
    std::atomic<std::uint64_t> synced_count_{0U};
    std::atomic<std::uint64_t> blocked_doors_reflected_{0U};
    std::atomic<std::uint64_t> isolated_doors_reflected_{0U};
    std::atomic<std::uint64_t> failed_count_{0U};
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_BSM_AI_DECISION_BRIDGE_HPP
