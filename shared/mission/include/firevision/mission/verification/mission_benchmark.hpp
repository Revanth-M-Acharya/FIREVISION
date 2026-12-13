#ifndef FIREVISION_MISSION_VERIFICATION_MISSION_BENCHMARK_HPP
#define FIREVISION_MISSION_VERIFICATION_MISSION_BENCHMARK_HPP

#include <cstddef>

#include "firevision/mission/domain/mission_domain_types.hpp"

namespace firevision::mission::verification {

struct MissionBenchmarkConfig {
    std::size_t occupant_count{1000U};
    std::size_t responder_count{100U};
    std::size_t max_missions{500U};
    std::size_t room_count{50U};
    std::size_t iterations{3U};
};

struct MissionBenchmarkReport {
    double mission_generation_ms{0.0};
    double mission_replan_ms{0.0};
    double recommendation_generation_ms{0.0};
    std::size_t victims_processed{0U};
    std::size_t responders_evaluated{0U};
    std::size_t missions_generated{0U};
    std::size_t recommendations_generated{0U};
    bool within_release_budgets{false};
};

class MissionBenchmarkRunner final {
public:
    [[nodiscard]] static MissionInputSnapshot build_synthetic_input(
        const MissionBenchmarkConfig& config = {});

    [[nodiscard]] static MissionBenchmarkReport run(
        const MissionBenchmarkConfig& config = {});
};

} // namespace firevision::mission::verification

#endif // FIREVISION_MISSION_VERIFICATION_MISSION_BENCHMARK_HPP
