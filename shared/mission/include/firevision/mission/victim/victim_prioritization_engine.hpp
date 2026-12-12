#ifndef FIREVISION_MISSION_VICTIM_VICTIM_PRIORITIZATION_ENGINE_HPP
#define FIREVISION_MISSION_VICTIM_VICTIM_PRIORITIZATION_ENGINE_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "firevision/mission/domain/mission_domain_types.hpp"
#include "firevision/mission/victim/victim_strategy.hpp"
#include "firevision/sensors/hazard_engine_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::mission::victim {

struct VictimPrioritizationSummary {
    std::size_t total_victims{0U};
    std::size_t active_victims{0U};
    std::array<std::size_t, kVictimPriorityBucketCount> bucket_counts{};
    double average_survivability{1.0};
    double max_danger_index{0.0};
    double average_confidence{1.0};
};

struct VictimPrioritizationResult {
    std::vector<VictimProfile> prioritized_victims{};
    std::vector<MissionDecision> decisions{};
    VictimPrioritizationSummary summary{};
};

class VictimPrioritizationEngine final {
public:
    explicit VictimPrioritizationEngine(
        std::unique_ptr<IVictimScoringStrategy> strategy = nullptr);

    ~VictimPrioritizationEngine() = default;
    VictimPrioritizationEngine(const VictimPrioritizationEngine&) = delete;
    VictimPrioritizationEngine& operator=(const VictimPrioritizationEngine&) = delete;
    VictimPrioritizationEngine(VictimPrioritizationEngine&&) noexcept = default;
    VictimPrioritizationEngine& operator=(VictimPrioritizationEngine&&) noexcept = default;

    void set_strategy(std::unique_ptr<IVictimScoringStrategy> strategy);
    [[nodiscard]] const IVictimScoringStrategy& strategy() const noexcept;

    [[nodiscard]] VictimPrioritizationResult prioritize(
        const MissionInputSnapshot& input) const;

    [[nodiscard]] VictimPrioritizationResult prioritize(
        const std::vector<VictimProfile>& victims,
        const std::vector<sensors::RoomHazardAssessment>& hazards,
        time::Timestamp timestamp,
        std::uint64_t version) const;

    [[nodiscard]] std::vector<VictimProfile> top_k_active(
        const VictimPrioritizationResult& result,
        std::size_t k) const;

    [[nodiscard]] static int bucket_urgency_rank(VictimPriorityBucket bucket) noexcept;

private:
    std::unique_ptr<IVictimScoringStrategy> strategy_{};
};

} // namespace firevision::mission::victim

#endif // FIREVISION_MISSION_VICTIM_VICTIM_PRIORITIZATION_ENGINE_HPP
