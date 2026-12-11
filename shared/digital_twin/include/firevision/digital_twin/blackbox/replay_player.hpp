#ifndef FIREVISION_DIGITAL_TWIN_BLACKBOX_REPLAY_PLAYER_HPP
#define FIREVISION_DIGITAL_TWIN_BLACKBOX_REPLAY_PLAYER_HPP

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/digital_twin/blackbox/blackbox_recorder.hpp"
#include "firevision/digital_twin/rendering/render_snapshot.hpp"

namespace firevision::digital_twin {

struct ReplayFrameResult {
    std::size_t record_index{0U};
    std::uint64_t sequence{0U};
    std::uint64_t timestamp_ns{0U};
    std::uint64_t bsm_version{0U};
    BlackboxRecordKind kind{BlackboxRecordKind::DeltaFrame};
    std::string summary{};
    std::optional<RenderSnapshot> snapshot{};
};

// Strictly read-only deterministic FVBB journal decoder & keyframe-indexed seeker (Phase 4.9).
class ReplayPlayer final {
public:
    static constexpr bool is_read_only() noexcept { return true; }

    ReplayPlayer() = default;
    ~ReplayPlayer() = default;

    ReplayPlayer(const ReplayPlayer&) = delete;
    ReplayPlayer& operator=(const ReplayPlayer&) = delete;

    [[nodiscard]] core::Status load_journal(BlackboxJournal journal);
    [[nodiscard]] core::Status load_from_bytes(const std::vector<std::uint8_t>& bytes);
    [[nodiscard]] core::Status load_from_file(const std::string& file_path);

    [[nodiscard]] core::Result<ReplayFrameResult> frame_at(std::uint64_t timestamp_ns) const;
    [[nodiscard]] core::Result<ReplayFrameResult> frame_at_index(std::size_t index) const;
    [[nodiscard]] std::size_t find_nearest_keyframe_index(std::uint64_t timestamp_ns) const noexcept;
    [[nodiscard]] std::size_t index_for_timestamp(std::uint64_t timestamp_ns) const noexcept;

    [[nodiscard]] bool is_loaded() const noexcept;
    [[nodiscard]] std::size_t record_count() const noexcept;
    [[nodiscard]] std::size_t keyframe_count() const noexcept;
    [[nodiscard]] std::uint64_t start_timestamp_ns() const noexcept;
    [[nodiscard]] std::uint64_t end_timestamp_ns() const noexcept;
    [[nodiscard]] std::uint64_t total_duration_ns() const noexcept;
    [[nodiscard]] std::vector<BlackboxBookmark> bookmarks() const;

private:
    [[nodiscard]] std::size_t resolve_record_index_locked(
        std::uint64_t timestamp_ns) const noexcept;
    [[nodiscard]] std::size_t nearest_keyframe_before_locked(
        std::size_t target_idx) const noexcept;
    [[nodiscard]] core::Result<ReplayFrameResult> decode_at_index_locked(
        std::size_t target_idx) const;

    mutable std::mutex mutex_{};
    bool loaded_{false};
    BlackboxJournal journal_{};
    std::vector<std::size_t> keyframe_indices_{};
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_BLACKBOX_REPLAY_PLAYER_HPP
