#ifndef FIREVISION_DIGITAL_TWIN_BLACKBOX_BLACKBOX_RECORDER_HPP
#define FIREVISION_DIGITAL_TWIN_BLACKBOX_BLACKBOX_RECORDER_HPP

#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/digital_twin/rendering/render_snapshot.hpp"
#include "firevision/serialization/serialization.hpp"

namespace firevision::digital_twin {

inline constexpr std::uint32_t kBlackboxJournalMagic = 0x46564242U; // "FVBB"
inline constexpr serialization::ContractVersion kBlackboxJournalVersion{1U, 0U, 0U};

enum class BlackboxRecordKind : std::uint8_t {
    Keyframe = 0U,
    DeltaFrame = 1U,
    SensorEvent = 2U,
    DecisionReplan = 3U,
    AlarmEvent = 4U,
    BookmarkEvent = 5U,
    SystemHealthEvent = 6U
};

[[nodiscard]] constexpr const char* to_string(BlackboxRecordKind k) noexcept {
    switch (k) {
        case BlackboxRecordKind::Keyframe: return "Keyframe";
        case BlackboxRecordKind::DeltaFrame: return "DeltaFrame";
        case BlackboxRecordKind::SensorEvent: return "SensorEvent";
        case BlackboxRecordKind::DecisionReplan: return "DecisionReplan";
        case BlackboxRecordKind::AlarmEvent: return "AlarmEvent";
        case BlackboxRecordKind::BookmarkEvent: return "BookmarkEvent";
        case BlackboxRecordKind::SystemHealthEvent: return "SystemHealthEvent";
    }
    return "DeltaFrame";
}

struct BlackboxRecord {
    std::uint64_t sequence{0U};
    std::uint64_t timestamp_ns{0U};
    std::uint64_t bsm_version{0U};
    BlackboxRecordKind kind{BlackboxRecordKind::DeltaFrame};
    bool is_keyframe{false};
    std::string summary{};
    std::vector<std::uint8_t> snapshot_payload{};
    std::uint64_t prev_chain_hash{0U};
    std::uint64_t record_hash{0U};

    BlackboxRecord() = default;
    BlackboxRecord(const BlackboxRecord& other);
    BlackboxRecord(BlackboxRecord&& other) noexcept = default;
    BlackboxRecord& operator=(const BlackboxRecord& other);
    BlackboxRecord& operator=(BlackboxRecord&& other) noexcept = default;
    ~BlackboxRecord() = default;
};

struct BlackboxBookmark {
    std::uint64_t bookmark_id{0U};
    std::uint64_t sequence{0U};
    std::uint64_t timestamp_ns{0U};
    std::string label{};
    std::string category{"Operator"};
};

struct BlackboxJournal final : public serialization::Serializable {
    std::uint64_t building_id{0U};
    std::uint64_t created_at_ns{0U};
    std::vector<BlackboxRecord> records{};
    std::vector<BlackboxBookmark> bookmarks{};

    BlackboxJournal() = default;
    BlackboxJournal(const BlackboxJournal& other);
    BlackboxJournal(BlackboxJournal&& other) noexcept = default;
    BlackboxJournal& operator=(const BlackboxJournal& other);
    BlackboxJournal& operator=(BlackboxJournal&& other) noexcept = default;
    ~BlackboxJournal() override = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kBlackboxJournalVersion;
    }

    [[nodiscard]] bool verify_chain_integrity() const noexcept;
};

struct BlackboxRecorderConfig {
    std::size_t max_memory_frames{4096U};
    std::size_t keyframe_interval{60U};
};

// Append-only FNV-1a chain-hashed Blackbox Flight Recorder for Digital Twin (Phase 4.9).
class BlackboxRecorder final {
public:
    explicit BlackboxRecorder(BlackboxRecorderConfig config = BlackboxRecorderConfig{},
                              std::string recorder_id = "dt-blackbox-recorder");
    ~BlackboxRecorder() = default;

    BlackboxRecorder(const BlackboxRecorder&) = delete;
    BlackboxRecorder& operator=(const BlackboxRecorder&) = delete;

    void start_recording(std::uint64_t building_id, std::uint64_t started_at_ns = 0U);
    void stop_recording();
    [[nodiscard]] bool is_recording() const noexcept;

    core::Status record_frame(const RenderSnapshot& frame, std::string summary = {});
    core::Status record_event(BlackboxRecordKind kind,
                              std::uint64_t timestamp_ns,
                              std::uint64_t bsm_version,
                              std::string summary);
    std::uint64_t add_bookmark(std::uint64_t timestamp_ns,
                               std::string label,
                               std::string category = "Operator");

    [[nodiscard]] bool verify_integrity() const noexcept;
    [[nodiscard]] BlackboxJournal snapshot_journal() const;
    [[nodiscard]] std::vector<std::uint8_t> export_journal() const;
    [[nodiscard]] core::Status save_to_file(const std::string& file_path) const;

    [[nodiscard]] static std::vector<std::uint8_t> serialize_journal(
        const BlackboxJournal& journal);
    [[nodiscard]] static core::Result<BlackboxJournal> import_journal(
        const std::vector<std::uint8_t>& bytes);
    [[nodiscard]] static core::Result<BlackboxJournal> load_from_file(
        const std::string& file_path);

    [[nodiscard]] std::size_t record_count() const noexcept;
    [[nodiscard]] std::size_t keyframe_count() const noexcept;
    [[nodiscard]] std::size_t bookmark_count() const noexcept;
    [[nodiscard]] std::uint64_t head_chain_hash() const noexcept;

private:
    static std::uint64_t compute_record_hash(const BlackboxRecord& rec) noexcept;

    BlackboxRecorderConfig config_;
    std::string id_;
    mutable std::mutex mutex_{};
    bool recording_{false};
    std::uint64_t building_id_{0U};
    std::uint64_t created_at_ns_{0U};
    std::uint64_t next_seq_{1U};
    std::uint64_t next_bookmark_id_{1U};
    std::uint64_t chain_hash_{14695981039346656037ULL};
    std::size_t frames_since_keyframe_{0U};
    std::deque<BlackboxRecord> records_{};
    std::vector<BlackboxBookmark> bookmarks_{};
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_BLACKBOX_BLACKBOX_RECORDER_HPP
