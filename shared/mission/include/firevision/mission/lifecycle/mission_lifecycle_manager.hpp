#ifndef FIREVISION_MISSION_LIFECYCLE_MISSION_LIFECYCLE_MANAGER_HPP
#define FIREVISION_MISSION_LIFECYCLE_MISSION_LIFECYCLE_MANAGER_HPP

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "firevision/mission/domain/mission_domain_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::mission::lifecycle {

struct LifecycleTransitionResult {
    bool accepted{false};
    MissionID mission_id{};
    MissionStatus from_status{MissionStatus::Created};
    MissionStatus to_status{MissionStatus::Created};
    std::string rejection_reason{};
    MissionTimelineEntry timeline_entry{};
    MissionDecision decision{};
};

class MissionLifecycleManager final {
public:
    MissionLifecycleManager() = default;
    ~MissionLifecycleManager() = default;
    MissionLifecycleManager(const MissionLifecycleManager&) = delete;
    MissionLifecycleManager& operator=(const MissionLifecycleManager&) = delete;
    MissionLifecycleManager(MissionLifecycleManager&&) = delete;
    MissionLifecycleManager& operator=(MissionLifecycleManager&&) = delete;

    [[nodiscard]] static bool is_valid_transition(
        MissionStatus from,
        MissionStatus to) noexcept;

    void set_replay_mode(bool enabled);
    [[nodiscard]] bool is_replay_mode() const;

    bool register_mission(
        const MissionState& mission,
        time::Timestamp timestamp,
        std::uint64_t tick,
        const std::string& actor = "MissionPlanner");

    [[nodiscard]] LifecycleTransitionResult transition(
        MissionID mission_id,
        MissionStatus to_status,
        time::Timestamp timestamp,
        std::uint64_t tick,
        const std::string& reason,
        const std::string& actor = "system");

    bool update_progress(
        MissionID mission_id,
        const MissionProgress& progress,
        time::Timestamp timestamp,
        std::uint64_t tick);

    [[nodiscard]] std::vector<LifecycleTransitionResult> check_timeouts(
        time::Timestamp now,
        std::uint64_t tick);

    [[nodiscard]] std::optional<MissionExecutionState> execution_state(
        MissionID mission_id) const;
    [[nodiscard]] std::optional<MissionHistory> history(
        MissionID mission_id) const;
    [[nodiscard]] std::vector<MissionTimelineEntry> all_timeline_entries() const;
    [[nodiscard]] std::size_t active_count() const;
    [[nodiscard]] std::size_t total_count() const;

private:
    struct ManagedMission {
        MissionState mission{};
        MissionExecutionState exec{};
        MissionHistory history{};
    };

    mutable std::mutex mutex_{};
    bool replay_mode_{false};
    std::uint64_t next_seq_{1U};
    std::uint64_t next_decision_id_{1U};
    std::unordered_map<std::uint64_t, ManagedMission> missions_{};
    std::vector<MissionTimelineEntry> global_timeline_{};
};

} // namespace firevision::mission::lifecycle

#endif // FIREVISION_MISSION_LIFECYCLE_MISSION_LIFECYCLE_MANAGER_HPP
