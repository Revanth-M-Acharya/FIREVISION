#ifndef FIREVISION_MISSION_TIMELINE_MISSION_TIMELINE_RECORDER_HPP
#define FIREVISION_MISSION_TIMELINE_MISSION_TIMELINE_RECORDER_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "firevision/mission/domain/mission_domain_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::mission::timeline {

struct MissionJournalFrame {
    std::uint64_t frame_index{0U};
    std::uint64_t simulation_tick{0U};
    time::Timestamp timestamp{};
    std::vector<MissionTimelineEntry> entries{};
    std::shared_ptr<const MissionSnapshot> snapshot{};
};

class MissionTimelineRecorder final {
public:
    explicit MissionTimelineRecorder(
        std::size_t max_frames = 4096U,
        std::string recorder_id = "mission-timeline-recorder");

    ~MissionTimelineRecorder() = default;
    MissionTimelineRecorder(const MissionTimelineRecorder&) = delete;
    MissionTimelineRecorder& operator=(const MissionTimelineRecorder&) = delete;
    MissionTimelineRecorder(MissionTimelineRecorder&&) = delete;
    MissionTimelineRecorder& operator=(MissionTimelineRecorder&&) = delete;

    void set_replay_mode(bool enabled);
    [[nodiscard]] bool is_replay_mode() const;

    [[nodiscard]] bool record_entry(const MissionTimelineEntry& entry);
    [[nodiscard]] bool record_snapshot(
        std::shared_ptr<const MissionSnapshot> snapshot,
        const std::vector<MissionTimelineEntry>& entries = {});

    [[nodiscard]] MissionRecorderMetadata metadata() const;
    [[nodiscard]] std::vector<MissionTimelineEntry> entries() const;
    [[nodiscard]] std::vector<MissionJournalFrame> frames() const;

    [[nodiscard]] std::vector<std::uint8_t> serialize_fvmr() const;
    [[nodiscard]] static bool deserialize_fvmr(
        const std::vector<std::uint8_t>& bytes,
        MissionRecorderMetadata& out_meta,
        std::vector<MissionJournalFrame>& out_frames,
        std::string* out_error = nullptr);

    [[nodiscard]] std::string serialize_json() const;

private:
    mutable std::mutex mutex_{};
    std::size_t max_frames_{4096U};
    bool replay_mode_{false};
    MissionRecorderMetadata metadata_{};
    std::uint64_t next_frame_index_{0U};
    std::vector<MissionTimelineEntry> entries_{};
    std::vector<MissionJournalFrame> frames_{};
};

// Strictly read-only deterministic replay player over immutable MissionSnapshot history.
class MissionReplayPlayer final {
public:
    explicit MissionReplayPlayer(
        std::vector<MissionJournalFrame> frames = {},
        MissionRecorderMetadata metadata = {});

    ~MissionReplayPlayer() = default;
    MissionReplayPlayer(const MissionReplayPlayer&) = delete;
    MissionReplayPlayer& operator=(const MissionReplayPlayer&) = delete;
    MissionReplayPlayer(MissionReplayPlayer&&) noexcept = default;
    MissionReplayPlayer& operator=(MissionReplayPlayer&&) noexcept = default;

    [[nodiscard]] bool load_from_fvmr(
        const std::vector<std::uint8_t>& bytes,
        std::string* out_error = nullptr);

    [[nodiscard]] bool is_replay_mode() const noexcept { return true; }
    [[nodiscard]] std::size_t frame_count() const noexcept { return frames_.size(); }
    [[nodiscard]] std::size_t cursor() const noexcept { return cursor_; }

    [[nodiscard]] std::shared_ptr<const MissionSnapshot> current_snapshot() const;
    [[nodiscard]] std::shared_ptr<const MissionSnapshot> seek_tick(std::uint64_t tick);
    [[nodiscard]] std::shared_ptr<const MissionSnapshot> step_forward();
    [[nodiscard]] std::shared_ptr<const MissionSnapshot> step_backward();
    [[nodiscard]] MissionReplayMetadata replay_metadata() const;

private:
    std::vector<MissionJournalFrame> frames_{};
    MissionRecorderMetadata metadata_{};
    std::size_t cursor_{0U};
    bool integrity_verified_{true};
};

} // namespace firevision::mission::timeline

#endif // FIREVISION_MISSION_TIMELINE_MISSION_TIMELINE_RECORDER_HPP
