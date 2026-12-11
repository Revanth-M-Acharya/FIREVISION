#include "firevision/digital_twin/blackbox/replay_player.hpp"

#include <algorithm>
#include <utility>

#include "firevision/digital_twin/serialization/digital_twin_codec.hpp"

namespace firevision::digital_twin {

core::Status ReplayPlayer::load_journal(BlackboxJournal journal) {
    if (!journal.verify_chain_integrity()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "ReplayPlayer rejected corrupted BlackboxJournal chain");
    }
    std::vector<std::size_t> kf;
    for (std::size_t i = 0U; i < journal.records.size(); ++i) {
        if (journal.records[i].is_keyframe && !journal.records[i].snapshot_payload.empty()) {
            kf.push_back(i);
        }
    }
    std::lock_guard<std::mutex> lock(mutex_);
    journal_ = std::move(journal);
    keyframe_indices_ = std::move(kf);
    loaded_ = true;
    return core::Status::success();
}

core::Status ReplayPlayer::load_from_bytes(const std::vector<std::uint8_t>& bytes) {
    auto res = BlackboxRecorder::import_journal(bytes);
    if (!res.ok()) {
        return res.status();
    }
    return load_journal(std::move(res).value());
}

core::Status ReplayPlayer::load_from_file(const std::string& file_path) {
    auto res = BlackboxRecorder::load_from_file(file_path);
    if (!res.ok()) {
        return res.status();
    }
    return load_journal(std::move(res).value());
}

std::size_t ReplayPlayer::resolve_record_index_locked(std::uint64_t timestamp_ns) const noexcept {
    if (journal_.records.empty()) {
        return 0U;
    }
    const auto it = std::upper_bound(
        journal_.records.begin(), journal_.records.end(), timestamp_ns,
        [](std::uint64_t ts, const BlackboxRecord& rec) { return ts < rec.timestamp_ns; });
    if (it == journal_.records.begin()) {
        return 0U;
    }
    return static_cast<std::size_t>((it - journal_.records.begin()) - 1);
}

std::size_t ReplayPlayer::nearest_keyframe_before_locked(std::size_t target_idx) const noexcept {
    if (keyframe_indices_.empty()) {
        return 0U;
    }
    const auto it = std::upper_bound(keyframe_indices_.begin(), keyframe_indices_.end(), target_idx);
    if (it == keyframe_indices_.begin()) {
        return 0U;
    }
    return *std::prev(it);
}

core::Result<ReplayFrameResult> ReplayPlayer::decode_at_index_locked(std::size_t target_idx) const {
    if (!loaded_ || target_idx >= journal_.records.size()) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument, "Replay record index out of range");
    }

    const std::size_t kf_idx = nearest_keyframe_before_locked(target_idx);
    std::optional<RenderSnapshot> reconstructed{};
    for (std::size_t i = kf_idx; i <= target_idx; ++i) {
        const auto& rec = journal_.records[i];
        if (!rec.snapshot_payload.empty()) {
            auto dec = DigitalTwinBinaryCodec::deserialize_snapshot(rec.snapshot_payload);
            if (!dec.ok()) {
                return dec.status();
            }
            reconstructed = std::move(dec).value();
        }
    }

    const auto& cur = journal_.records[target_idx];
    ReplayFrameResult out;
    out.record_index = target_idx;
    out.sequence = cur.sequence;
    out.timestamp_ns = cur.timestamp_ns;
    out.bsm_version = cur.bsm_version;
    out.kind = cur.kind;
    out.summary = cur.summary;
    out.snapshot = std::move(reconstructed);
    return out;
}

core::Result<ReplayFrameResult> ReplayPlayer::frame_at(std::uint64_t timestamp_ns) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!loaded_ || journal_.records.empty()) {
        return core::Status::failure(
            core::ErrorCode::NotFound, "No loaded Blackbox journal records");
    }
    return decode_at_index_locked(resolve_record_index_locked(timestamp_ns));
}

core::Result<ReplayFrameResult> ReplayPlayer::frame_at_index(std::size_t index) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return decode_at_index_locked(index);
}

std::size_t ReplayPlayer::find_nearest_keyframe_index(std::uint64_t timestamp_ns) const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!loaded_ || journal_.records.empty()) {
        return 0U;
    }
    return nearest_keyframe_before_locked(resolve_record_index_locked(timestamp_ns));
}

std::size_t ReplayPlayer::index_for_timestamp(std::uint64_t timestamp_ns) const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return resolve_record_index_locked(timestamp_ns);
}

bool ReplayPlayer::is_loaded() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return loaded_;
}

std::size_t ReplayPlayer::record_count() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return journal_.records.size();
}

std::size_t ReplayPlayer::keyframe_count() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return keyframe_indices_.size();
}

std::uint64_t ReplayPlayer::start_timestamp_ns() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return journal_.records.empty() ? 0U : journal_.records.front().timestamp_ns;
}

std::uint64_t ReplayPlayer::end_timestamp_ns() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return journal_.records.empty() ? 0U : journal_.records.back().timestamp_ns;
}

std::uint64_t ReplayPlayer::total_duration_ns() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    if (journal_.records.size() < 2U) {
        return 0U;
    }
    return journal_.records.back().timestamp_ns - journal_.records.front().timestamp_ns;
}

std::vector<BlackboxBookmark> ReplayPlayer::bookmarks() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return journal_.bookmarks;
}

} // namespace firevision::digital_twin
