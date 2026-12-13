#include "firevision/mission/timeline/mission_timeline_recorder.hpp"

#include <algorithm>
#include <sstream>

#include "firevision/mission/domain/mission_codec.hpp"
#include "firevision/mission/mission_types.hpp"

namespace firevision::mission::timeline {
namespace {

[[nodiscard]] std::uint64_t fnv1a_64(const std::uint8_t* data, std::size_t len) noexcept {
    std::uint64_t h = 14695981039346656037ULL;
    for (std::size_t i = 0U; i < len; ++i) {
        h ^= static_cast<std::uint64_t>(data[i]);
        h *= 1099511628211ULL;
    }
    return h;
}

void w_u8(std::vector<std::uint8_t>& o, std::uint8_t v) { o.push_back(v); }

void w_u16(std::vector<std::uint8_t>& o, std::uint16_t v) {
    o.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    o.push_back(static_cast<std::uint8_t>(v & 0xFFU));
}

void w_u32(std::vector<std::uint8_t>& o, std::uint32_t v) {
    for (int s = 24; s >= 0; s -= 8) {
        o.push_back(static_cast<std::uint8_t>((v >> static_cast<unsigned>(s)) & 0xFFU));
    }
}

void w_u64(std::vector<std::uint8_t>& o, std::uint64_t v) {
    for (int s = 56; s >= 0; s -= 8) {
        o.push_back(static_cast<std::uint8_t>((v >> static_cast<unsigned>(s)) & 0xFFU));
    }
}

void w_str(std::vector<std::uint8_t>& o, const std::string& s) {
    w_u32(o, static_cast<std::uint32_t>(s.size()));
    o.insert(o.end(), s.begin(), s.end());
}

struct Reader {
    const std::vector<std::uint8_t>& buf;
    std::size_t off{0U};

    [[nodiscard]] bool has(std::size_t n) const noexcept { return off + n <= buf.size(); }

    bool r_u8(std::uint8_t& out) noexcept {
        if (!has(1U)) return false;
        out = buf[off++];
        return true;
    }

    bool r_u16(std::uint16_t& out) noexcept {
        if (!has(2U)) return false;
        out = static_cast<std::uint16_t>(
            (static_cast<std::uint16_t>(buf[off]) << 8U) |
            static_cast<std::uint16_t>(buf[off + 1U]));
        off += 2U;
        return true;
    }

    bool r_u32(std::uint32_t& out) noexcept {
        if (!has(4U)) return false;
        out = (static_cast<std::uint32_t>(buf[off]) << 24U) |
              (static_cast<std::uint32_t>(buf[off + 1U]) << 16U) |
              (static_cast<std::uint32_t>(buf[off + 2U]) << 8U) |
              static_cast<std::uint32_t>(buf[off + 3U]);
        off += 4U;
        return true;
    }

    bool r_u64(std::uint64_t& out) noexcept {
        if (!has(8U)) return false;
        out = 0ULL;
        for (int i = 0; i < 8; ++i) {
            out = (out << 8U) | static_cast<std::uint64_t>(buf[off + static_cast<std::size_t>(i)]);
        }
        off += 8U;
        return true;
    }

    bool r_str(std::string& out) {
        std::uint32_t len = 0U;
        if (!r_u32(len) || !has(len)) return false;
        out.assign(
            reinterpret_cast<const char*>(buf.data() + off),
            static_cast<std::size_t>(len));
        off += len;
        return true;
    }

    bool r_bytes(std::vector<std::uint8_t>& out) {
        std::uint32_t len = 0U;
        if (!r_u32(len) || !has(len)) return false;
        out.assign(buf.begin() + static_cast<std::ptrdiff_t>(off),
                   buf.begin() + static_cast<std::ptrdiff_t>(off + len));
        off += len;
        return true;
    }
};

} // namespace

MissionTimelineRecorder::MissionTimelineRecorder(
    std::size_t max_frames,
    std::string recorder_id)
    : max_frames_(std::max<std::size_t>(1U, max_frames)) {
    metadata_.recorder_id = std::move(recorder_id);
    metadata_.contract_version = kMissionContractVersion;
    metadata_.append_only = true;
}

void MissionTimelineRecorder::set_replay_mode(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    replay_mode_ = enabled;
}

bool MissionTimelineRecorder::is_replay_mode() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return replay_mode_;
}

bool MissionTimelineRecorder::record_entry(const MissionTimelineEntry& entry) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (replay_mode_) {
        return false;
    }
    if (metadata_.entry_count == 0U) {
        metadata_.started_at = entry.timestamp;
    }
    entries_.push_back(entry);
    ++metadata_.entry_count;
    return true;
}

bool MissionTimelineRecorder::record_snapshot(
    std::shared_ptr<const MissionSnapshot> snapshot,
    const std::vector<MissionTimelineEntry>& entries) {
    if (snapshot == nullptr) {
        return false;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (replay_mode_) {
        return false;
    }
    if (metadata_.entry_count == 0U && frames_.empty()) {
        metadata_.started_at = snapshot->timestamp;
    }

    for (const auto& e : entries) {
        entries_.push_back(e);
        ++metadata_.entry_count;
    }

    MissionJournalFrame frame{};
    frame.frame_index = next_frame_index_++;
    frame.simulation_tick = snapshot->simulation_tick;
    frame.timestamp = snapshot->timestamp;
    frame.entries = entries;
    frame.snapshot = std::move(snapshot);

    if (frames_.size() >= max_frames_) {
        frames_.erase(frames_.begin());
    }
    frames_.push_back(std::move(frame));
    return true;
}

MissionRecorderMetadata MissionTimelineRecorder::metadata() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return metadata_;
}

std::vector<MissionTimelineEntry> MissionTimelineRecorder::entries() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return entries_;
}

std::vector<MissionJournalFrame> MissionTimelineRecorder::frames() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return frames_;
}

std::vector<std::uint8_t> MissionTimelineRecorder::serialize_fvmr() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::uint8_t> buf;
    buf.reserve(512U + frames_.size() * 256U);

    w_u32(buf, kMissionRecorderMagic);
    w_u16(buf, metadata_.contract_version.major);
    w_u16(buf, metadata_.contract_version.minor);
    w_u16(buf, metadata_.contract_version.patch);
    w_str(buf, metadata_.recorder_id);
    w_u64(buf, metadata_.started_at.nanoseconds());
    w_u8(buf, static_cast<std::uint8_t>(metadata_.started_at.domain()));
    w_u64(buf, metadata_.entry_count);

    w_u32(buf, static_cast<std::uint32_t>(frames_.size()));
    for (const auto& f : frames_) {
        w_u64(buf, f.frame_index);
        w_u64(buf, f.simulation_tick);
        w_u64(buf, f.timestamp.nanoseconds());
        w_u8(buf, static_cast<std::uint8_t>(f.timestamp.domain()));

        w_u32(buf, static_cast<std::uint32_t>(f.entries.size()));
        for (const auto& e : f.entries) {
            w_u64(buf, e.sequence_number);
            w_u8(buf, static_cast<std::uint8_t>(e.event_kind));
            w_u64(buf, e.mission_id.value());
            w_u8(buf, static_cast<std::uint8_t>(e.from_status));
            w_u8(buf, static_cast<std::uint8_t>(e.to_status));
            w_u64(buf, e.timestamp.nanoseconds());
            w_u8(buf, static_cast<std::uint8_t>(e.timestamp.domain()));
            w_u64(buf, e.simulation_tick);
            w_str(buf, e.reason);
            w_str(buf, e.actor);
        }

        const std::vector<std::uint8_t> snap_bin =
            f.snapshot != nullptr
                ? MissionCodec::serialize_binary(*f.snapshot)
                : std::vector<std::uint8_t>{};
        w_u32(buf, static_cast<std::uint32_t>(snap_bin.size()));
        buf.insert(buf.end(), snap_bin.begin(), snap_bin.end());
    }

    const std::uint64_t checksum = fnv1a_64(buf.data(), buf.size());
    w_u64(buf, checksum);
    return buf;
}

bool MissionTimelineRecorder::deserialize_fvmr(
    const std::vector<std::uint8_t>& bytes,
    MissionRecorderMetadata& out_meta,
    std::vector<MissionJournalFrame>& out_frames,
    std::string* out_error) {
    auto fail = [&](const std::string& msg) {
        if (out_error != nullptr) {
            *out_error = msg;
        }
        return false;
    };

    if (bytes.size() < 16U) {
        return fail("FVMR payload too short");
    }

    const std::size_t payload_len = bytes.size() - 8U;
    const std::uint64_t computed_crc = fnv1a_64(bytes.data(), payload_len);
    std::uint64_t stored_crc = 0ULL;
    for (int i = 0; i < 8; ++i) {
        stored_crc =
            (stored_crc << 8U) |
            static_cast<std::uint64_t>(bytes[payload_len + static_cast<std::size_t>(i)]);
    }
    if (computed_crc != stored_crc) {
        return fail("FVMR checksum mismatch (corrupted or tampered journal)");
    }

    Reader rd{bytes, 0U};
    std::uint32_t magic = 0U;
    if (!rd.r_u32(magic) || magic != kMissionRecorderMagic) {
        return fail("Invalid FVMR magic header");
    }

    if (!rd.r_u16(out_meta.contract_version.major) ||
        !rd.r_u16(out_meta.contract_version.minor) ||
        !rd.r_u16(out_meta.contract_version.patch)) {
        return fail("Truncated FVMR contract version");
    }
    if (out_meta.contract_version.major != kMissionContractVersion.major) {
        return fail("Incompatible FVMR major contract version");
    }

    std::uint64_t start_ns = 0ULL;
    std::uint8_t start_dom = 0U;
    if (!rd.r_str(out_meta.recorder_id) ||
        !rd.r_u64(start_ns) ||
        !rd.r_u8(start_dom) ||
        !rd.r_u64(out_meta.entry_count)) {
        return fail("Truncated FVMR metadata");
    }
    out_meta.started_at =
        time::Timestamp(start_ns, static_cast<time::ClockDomain>(start_dom));
    out_meta.append_only = true;
    out_meta.last_checksum_fnv1a = stored_crc;

    std::uint32_t frame_count = 0U;
    if (!rd.r_u32(frame_count)) {
        return fail("Missing FVMR frame count");
    }

    out_frames.clear();
    out_frames.reserve(frame_count);
    for (std::uint32_t fi = 0U; fi < frame_count; ++fi) {
        MissionJournalFrame f{};
        std::uint64_t f_ns = 0ULL;
        std::uint8_t f_dom = 0U;
        if (!rd.r_u64(f.frame_index) ||
            !rd.r_u64(f.simulation_tick) ||
            !rd.r_u64(f_ns) ||
            !rd.r_u8(f_dom)) {
            return fail("Truncated FVMR frame header");
        }
        f.timestamp = time::Timestamp(f_ns, static_cast<time::ClockDomain>(f_dom));

        std::uint32_t entry_count = 0U;
        if (!rd.r_u32(entry_count)) {
            return fail("Missing FVMR frame entry count");
        }
        f.entries.reserve(entry_count);
        for (std::uint32_t ei = 0U; ei < entry_count; ++ei) {
            MissionTimelineEntry e{};
            std::uint8_t ek = 0U;
            std::uint64_t mid = 0ULL;
            std::uint8_t fs = 0U;
            std::uint8_t ts = 0U;
            std::uint64_t e_ns = 0ULL;
            std::uint8_t e_dom = 0U;
            if (!rd.r_u64(e.sequence_number) ||
                !rd.r_u8(ek) ||
                !rd.r_u64(mid) ||
                !rd.r_u8(fs) ||
                !rd.r_u8(ts) ||
                !rd.r_u64(e_ns) ||
                !rd.r_u8(e_dom) ||
                !rd.r_u64(e.simulation_tick) ||
                !rd.r_str(e.reason) ||
                !rd.r_str(e.actor)) {
                return fail("Truncated FVMR timeline entry");
            }
            e.event_kind = static_cast<MissionEventKind>(ek);
            e.mission_id = MissionID{mid};
            e.from_status = static_cast<MissionStatus>(fs);
            e.to_status = static_cast<MissionStatus>(ts);
            e.timestamp = time::Timestamp(e_ns, static_cast<time::ClockDomain>(e_dom));
            f.entries.push_back(std::move(e));
        }

        std::vector<std::uint8_t> snap_bin;
        if (!rd.r_bytes(snap_bin)) {
            return fail("Truncated FVMR snapshot payload");
        }
        if (!snap_bin.empty()) {
            auto decoded_res = MissionCodec::deserialize_binary(snap_bin);
            if (!decoded_res.ok()) {
                return fail("FVMR snapshot decode failed: " + decoded_res.status().message);
            }
            f.snapshot = std::make_shared<const MissionSnapshot>(std::move(decoded_res.value()));
        }
        out_frames.push_back(std::move(f));
    }

    if (rd.off != payload_len) {
        return fail("FVMR trailing bytes mismatch");
    }
    return true;
}

std::string MissionTimelineRecorder::serialize_json() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::ostringstream os;
    os << "{\"recorder_id\":\"" << metadata_.recorder_id
       << "\",\"entry_count\":" << metadata_.entry_count
       << ",\"frame_count\":" << frames_.size() << "}";
    return os.str();
}

MissionReplayPlayer::MissionReplayPlayer(
    std::vector<MissionJournalFrame> frames,
    MissionRecorderMetadata metadata)
    : frames_(std::move(frames)),
      metadata_(std::move(metadata)) {}

bool MissionReplayPlayer::load_from_fvmr(
    const std::vector<std::uint8_t>& bytes,
    std::string* out_error) {
    MissionRecorderMetadata meta{};
    std::vector<MissionJournalFrame> decoded_frames;
    if (!MissionTimelineRecorder::deserialize_fvmr(bytes, meta, decoded_frames, out_error)) {
        integrity_verified_ = false;
        return false;
    }
    frames_ = std::move(decoded_frames);
    metadata_ = std::move(meta);
    cursor_ = 0U;
    integrity_verified_ = true;
    return true;
}

std::shared_ptr<const MissionSnapshot> MissionReplayPlayer::current_snapshot() const {
    if (frames_.empty() || cursor_ >= frames_.size()) {
        return nullptr;
    }
    return frames_[cursor_].snapshot;
}

std::shared_ptr<const MissionSnapshot> MissionReplayPlayer::seek_tick(std::uint64_t tick) {
    if (frames_.empty()) {
        return nullptr;
    }
    std::size_t best_idx = 0U;
    for (std::size_t i = 0U; i < frames_.size(); ++i) {
        if (frames_[i].simulation_tick <= tick) {
            best_idx = i;
        } else {
            break;
        }
    }
    cursor_ = best_idx;
    return frames_[cursor_].snapshot;
}

std::shared_ptr<const MissionSnapshot> MissionReplayPlayer::step_forward() {
    if (frames_.empty()) {
        return nullptr;
    }
    if (cursor_ + 1U < frames_.size()) {
        ++cursor_;
    }
    return frames_[cursor_].snapshot;
}

std::shared_ptr<const MissionSnapshot> MissionReplayPlayer::step_backward() {
    if (frames_.empty()) {
        return nullptr;
    }
    if (cursor_ > 0U) {
        --cursor_;
    }
    return frames_[cursor_].snapshot;
}

MissionReplayMetadata MissionReplayPlayer::replay_metadata() const {
    MissionReplayMetadata rm{};
    rm.replay_mode_read_only = true;
    rm.source_trace_id = metadata_.recorder_id;
    rm.replay_tick =
        (!frames_.empty() && cursor_ < frames_.size()) ? frames_[cursor_].simulation_tick : 0U;
    rm.total_recorded_ticks = frames_.size();
    rm.integrity_verified = integrity_verified_;
    return rm;
}

} // namespace firevision::mission::timeline
