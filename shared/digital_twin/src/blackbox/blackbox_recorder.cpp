#include "firevision/digital_twin/blackbox/blackbox_recorder.hpp"

#include <algorithm>
#include <fstream>
#include <utility>

#include "firevision/digital_twin/serialization/digital_twin_codec.hpp"

namespace firevision::digital_twin {

namespace {

template <typename T>
void copy_vec(std::vector<T>& dst, const std::vector<T>& src) {
    dst.clear();
    dst.reserve(src.size());
    for (const auto& x : src) {
        dst.push_back(x);
    }
}

std::uint64_t fnv1a_update(std::uint64_t h, const std::uint8_t* data, std::size_t len) noexcept {
    constexpr std::uint64_t kPrime = 1099511628211ULL;
    for (std::size_t i = 0U; i < len; ++i) {
        h ^= static_cast<std::uint64_t>(data[i]);
        h *= kPrime;
    }
    return h;
}

std::uint64_t fnv1a_u64(std::uint64_t h, std::uint64_t v) noexcept {
    std::uint8_t buf[8]{};
    for (int i = 0; i < 8; ++i) {
        buf[i] = static_cast<std::uint8_t>((v >> static_cast<unsigned>((7 - i) * 8)) & 0xFFU);
    }
    return fnv1a_update(h, buf, 8U);
}

void write_u8(std::vector<std::uint8_t>& out, std::uint8_t v) { out.push_back(v); }

void write_u32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    for (int s = 24; s >= 0; s -= 8) {
        out.push_back(static_cast<std::uint8_t>((v >> static_cast<unsigned>(s)) & 0xFFU));
    }
}

void write_u64(std::vector<std::uint8_t>& out, std::uint64_t v) {
    for (int s = 56; s >= 0; s -= 8) {
        out.push_back(static_cast<std::uint8_t>((v >> static_cast<unsigned>(s)) & 0xFFU));
    }
}

void write_bytes(std::vector<std::uint8_t>& out, const std::vector<std::uint8_t>& data) {
    write_u32(out, static_cast<std::uint32_t>(data.size()));
    out.insert(out.end(), data.begin(), data.end());
}

void write_str(std::vector<std::uint8_t>& out, const std::string& s) {
    write_u32(out, static_cast<std::uint32_t>(s.size()));
    for (const char c : s) {
        out.push_back(static_cast<std::uint8_t>(c));
    }
}

class BinReader {
public:
    explicit BinReader(const std::vector<std::uint8_t>& b) : buf_(b) {}

    [[nodiscard]] bool u8(std::uint8_t& v) noexcept {
        if (pos_ + 1U > buf_.size()) return false;
        v = buf_[pos_++];
        return true;
    }

    [[nodiscard]] bool u32(std::uint32_t& v) noexcept {
        if (pos_ + 4U > buf_.size()) return false;
        v = 0U;
        for (int i = 0; i < 4; ++i) {
            v = (v << 8U) | static_cast<std::uint32_t>(buf_[pos_++]);
        }
        return true;
    }

    [[nodiscard]] bool u64(std::uint64_t& v) noexcept {
        if (pos_ + 8U > buf_.size()) return false;
        v = 0U;
        for (int i = 0; i < 8; ++i) {
            v = (v << 8U) | static_cast<std::uint64_t>(buf_[pos_++]);
        }
        return true;
    }

    [[nodiscard]] bool str(std::string& s) {
        std::uint32_t len = 0U;
        if (!u32(len) || len > 1048576U || pos_ + len > buf_.size()) return false;
        s.assign(reinterpret_cast<const char*>(buf_.data() + pos_), len);
        pos_ += len;
        return true;
    }

    [[nodiscard]] bool bytes(std::vector<std::uint8_t>& dst) {
        std::uint32_t len = 0U;
        if (!u32(len) || len > 67108864U || pos_ + len > buf_.size()) return false;
        dst.assign(buf_.begin() + static_cast<std::ptrdiff_t>(pos_),
                   buf_.begin() + static_cast<std::ptrdiff_t>(pos_ + len));
        pos_ += len;
        return true;
    }

    [[nodiscard]] std::size_t pos() const noexcept { return pos_; }

private:
    const std::vector<std::uint8_t>& buf_;
    std::size_t pos_{0U};
};

} // namespace

BlackboxRecord::BlackboxRecord(const BlackboxRecord& other)
    : sequence(other.sequence),
      timestamp_ns(other.timestamp_ns),
      bsm_version(other.bsm_version),
      kind(other.kind),
      is_keyframe(other.is_keyframe),
      summary(other.summary),
      prev_chain_hash(other.prev_chain_hash),
      record_hash(other.record_hash) {
    copy_vec(snapshot_payload, other.snapshot_payload);
}

BlackboxRecord& BlackboxRecord::operator=(const BlackboxRecord& other) {
    if (this == &other) {
        return *this;
    }
    sequence = other.sequence;
    timestamp_ns = other.timestamp_ns;
    bsm_version = other.bsm_version;
    kind = other.kind;
    is_keyframe = other.is_keyframe;
    summary = other.summary;
    prev_chain_hash = other.prev_chain_hash;
    record_hash = other.record_hash;
    copy_vec(snapshot_payload, other.snapshot_payload);
    return *this;
}

BlackboxJournal::BlackboxJournal(const BlackboxJournal& other)
    : building_id(other.building_id), created_at_ns(other.created_at_ns) {
    copy_vec(records, other.records);
    copy_vec(bookmarks, other.bookmarks);
}

BlackboxJournal& BlackboxJournal::operator=(const BlackboxJournal& other) {
    if (this == &other) {
        return *this;
    }
    building_id = other.building_id;
    created_at_ns = other.created_at_ns;
    copy_vec(records, other.records);
    copy_vec(bookmarks, other.bookmarks);
    return *this;
}

std::uint64_t BlackboxRecorder::compute_record_hash(const BlackboxRecord& rec) noexcept {
    std::uint64_t h = 14695981039346656037ULL;
    h = fnv1a_u64(h, rec.prev_chain_hash);
    h = fnv1a_u64(h, rec.sequence);
    h = fnv1a_u64(h, rec.timestamp_ns);
    h = fnv1a_u64(h, rec.bsm_version);
    const std::uint8_t kbyte = static_cast<std::uint8_t>(rec.kind);
    const std::uint8_t kf = rec.is_keyframe ? 1U : 0U;
    h = fnv1a_update(h, &kbyte, 1U);
    h = fnv1a_update(h, &kf, 1U);
    if (!rec.summary.empty()) {
        h = fnv1a_update(h, reinterpret_cast<const std::uint8_t*>(rec.summary.data()),
                         rec.summary.size());
    }
    if (!rec.snapshot_payload.empty()) {
        h = fnv1a_update(h, rec.snapshot_payload.data(), rec.snapshot_payload.size());
    }
    return h;
}

bool BlackboxJournal::verify_chain_integrity() const noexcept {
    if (records.empty()) {
        return true;
    }
    std::uint64_t expected_prev = records.front().prev_chain_hash;
    for (const auto& rec : records) {
        if (rec.prev_chain_hash != expected_prev) {
            return false;
        }
        std::uint64_t h = 14695981039346656037ULL;
        h = fnv1a_u64(h, rec.prev_chain_hash);
        h = fnv1a_u64(h, rec.sequence);
        h = fnv1a_u64(h, rec.timestamp_ns);
        h = fnv1a_u64(h, rec.bsm_version);
        const std::uint8_t kbyte = static_cast<std::uint8_t>(rec.kind);
        const std::uint8_t kf = rec.is_keyframe ? 1U : 0U;
        h = fnv1a_update(h, &kbyte, 1U);
        h = fnv1a_update(h, &kf, 1U);
        if (!rec.summary.empty()) {
            h = fnv1a_update(h, reinterpret_cast<const std::uint8_t*>(rec.summary.data()),
                             rec.summary.size());
        }
        if (!rec.snapshot_payload.empty()) {
            h = fnv1a_update(h, rec.snapshot_payload.data(), rec.snapshot_payload.size());
        }
        if (h != rec.record_hash) {
            return false;
        }
        expected_prev = rec.record_hash;
    }
    return true;
}

BlackboxRecorder::BlackboxRecorder(BlackboxRecorderConfig config, std::string recorder_id)
    : config_(config),
      id_(recorder_id.empty() ? "dt-blackbox-recorder" : std::move(recorder_id)) {
    config_.max_memory_frames = std::max<std::size_t>(16U, config_.max_memory_frames);
    config_.keyframe_interval = std::max<std::size_t>(1U, config_.keyframe_interval);
}

void BlackboxRecorder::start_recording(std::uint64_t building_id, std::uint64_t started_at_ns) {
    std::lock_guard<std::mutex> lock(mutex_);
    recording_ = true;
    building_id_ = building_id;
    created_at_ns_ = started_at_ns;
    frames_since_keyframe_ = config_.keyframe_interval; // Force first frame as keyframe
}

void BlackboxRecorder::stop_recording() {
    std::lock_guard<std::mutex> lock(mutex_);
    recording_ = false;
}

bool BlackboxRecorder::is_recording() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return recording_;
}

core::Status BlackboxRecorder::record_frame(const RenderSnapshot& frame, std::string summary) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!recording_) {
        return core::Status::failure(core::ErrorCode::NotInitialized,
                                     "BlackboxRecorder is not actively recording");
    }

    BlackboxRecord rec;
    rec.sequence = next_seq_++;
    rec.timestamp_ns = frame.generated_at.nanoseconds();
    rec.bsm_version = frame.bsm_version;
    const bool make_keyframe = records_.empty() || (frames_since_keyframe_ >= config_.keyframe_interval);
    rec.kind = make_keyframe ? BlackboxRecordKind::Keyframe : BlackboxRecordKind::DeltaFrame;
    rec.is_keyframe = make_keyframe;
    rec.summary = std::move(summary);
    rec.snapshot_payload = DigitalTwinBinaryCodec::serialize_snapshot(frame);
    rec.prev_chain_hash = chain_hash_;
    rec.record_hash = compute_record_hash(rec);
    chain_hash_ = rec.record_hash;

    if (make_keyframe) {
        frames_since_keyframe_ = 1U;
    } else {
        ++frames_since_keyframe_;
    }

    records_.push_back(std::move(rec));
    while (records_.size() > config_.max_memory_frames) {
        records_.pop_front();
    }
    return core::Status::success();
}

core::Status BlackboxRecorder::record_event(BlackboxRecordKind kind,
                                            std::uint64_t timestamp_ns,
                                            std::uint64_t bsm_version,
                                            std::string summary) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!recording_) {
        return core::Status::failure(core::ErrorCode::NotInitialized,
                                     "BlackboxRecorder is not actively recording");
    }
    BlackboxRecord rec;
    rec.sequence = next_seq_++;
    rec.timestamp_ns = timestamp_ns;
    rec.bsm_version = bsm_version;
    rec.kind = kind;
    rec.is_keyframe = false;
    rec.summary = std::move(summary);
    rec.prev_chain_hash = chain_hash_;
    rec.record_hash = compute_record_hash(rec);
    chain_hash_ = rec.record_hash;

    records_.push_back(std::move(rec));
    while (records_.size() > config_.max_memory_frames) {
        records_.pop_front();
    }
    return core::Status::success();
}

std::uint64_t BlackboxRecorder::add_bookmark(std::uint64_t timestamp_ns,
                                             std::string label,
                                             std::string category) {
    std::lock_guard<std::mutex> lock(mutex_);
    BlackboxBookmark bm;
    bm.bookmark_id = next_bookmark_id_++;
    bm.sequence = next_seq_ > 1U ? (next_seq_ - 1U) : 0U;
    bm.timestamp_ns = timestamp_ns;
    bm.label = std::move(label);
    bm.category = std::move(category);
    bookmarks_.push_back(bm);
    return bm.bookmark_id;
}

bool BlackboxRecorder::verify_integrity() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    if (records_.empty()) {
        return true;
    }
    std::uint64_t expected_prev = records_.front().prev_chain_hash;
    for (const auto& r : records_) {
        if (r.prev_chain_hash != expected_prev || compute_record_hash(r) != r.record_hash) {
            return false;
        }
        expected_prev = r.record_hash;
    }
    return true;
}

BlackboxJournal BlackboxRecorder::snapshot_journal() const {
    std::lock_guard<std::mutex> lock(mutex_);
    BlackboxJournal j;
    j.building_id = building_id_;
    j.created_at_ns = created_at_ns_;
    j.records.assign(records_.begin(), records_.end());
    copy_vec(j.bookmarks, bookmarks_);
    return j;
}

std::vector<std::uint8_t> BlackboxRecorder::serialize_journal(const BlackboxJournal& journal) {
    std::vector<std::uint8_t> out;
    write_u32(out, kBlackboxJournalMagic);
    write_u8(out, kBlackboxJournalVersion.major);
    write_u8(out, kBlackboxJournalVersion.minor);
    write_u8(out, kBlackboxJournalVersion.patch);
    write_u64(out, journal.building_id);
    write_u64(out, journal.created_at_ns);
    write_u32(out, static_cast<std::uint32_t>(journal.records.size()));
    for (const auto& r : journal.records) {
        write_u64(out, r.sequence);
        write_u64(out, r.timestamp_ns);
        write_u64(out, r.bsm_version);
        write_u8(out, static_cast<std::uint8_t>(r.kind));
        write_u8(out, r.is_keyframe ? 1U : 0U);
        write_str(out, r.summary);
        write_bytes(out, r.snapshot_payload);
        write_u64(out, r.prev_chain_hash);
        write_u64(out, r.record_hash);
    }
    write_u32(out, static_cast<std::uint32_t>(journal.bookmarks.size()));
    for (const auto& bm : journal.bookmarks) {
        write_u64(out, bm.bookmark_id);
        write_u64(out, bm.sequence);
        write_u64(out, bm.timestamp_ns);
        write_str(out, bm.label);
        write_str(out, bm.category);
    }
    const std::uint64_t file_csum =
        fnv1a_update(14695981039346656037ULL, out.data(), out.size());
    write_u64(out, file_csum);
    return out;
}

core::Result<BlackboxJournal> BlackboxRecorder::import_journal(
    const std::vector<std::uint8_t>& bytes) {
    if (bytes.size() < 28U) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument, "FVBB buffer truncated");
    }
    const std::size_t body_len = bytes.size() - 8U;
    const std::uint64_t computed_csum =
        fnv1a_update(14695981039346656037ULL, bytes.data(), body_len);

    BinReader rd(bytes);
    std::uint32_t magic = 0U;
    std::uint8_t maj = 0U, minv = 0U, pat = 0U;
    if (!rd.u32(magic) || magic != kBlackboxJournalMagic ||
        !rd.u8(maj) || !rd.u8(minv) || !rd.u8(pat) ||
        maj != kBlackboxJournalVersion.major) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument, "Invalid FVBB magic or version");
    }

    BlackboxJournal out;
    if (!rd.u64(out.building_id) || !rd.u64(out.created_at_ns)) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument, "Truncated FVBB header");
    }

    std::uint32_t rec_cnt = 0U;
    if (!rd.u32(rec_cnt) || rec_cnt > 1000000U) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument, "Invalid FVBB record count");
    }
    out.records.reserve(rec_cnt);
    for (std::uint32_t i = 0U; i < rec_cnt; ++i) {
        BlackboxRecord r;
        std::uint8_t kb = 0U, kfb = 0U;
        if (!rd.u64(r.sequence) || !rd.u64(r.timestamp_ns) || !rd.u64(r.bsm_version) ||
            !rd.u8(kb) || !rd.u8(kfb) || !rd.str(r.summary) ||
            !rd.bytes(r.snapshot_payload) || !rd.u64(r.prev_chain_hash) ||
            !rd.u64(r.record_hash)) {
            return core::Status::failure(
                core::ErrorCode::InvalidArgument, "Truncated FVBB record");
        }
        r.kind = static_cast<BlackboxRecordKind>(kb);
        r.is_keyframe = (kfb != 0U);
        out.records.push_back(std::move(r));
    }

    std::uint32_t bm_cnt = 0U;
    if (!rd.u32(bm_cnt) || bm_cnt > 100000U) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument, "Invalid FVBB bookmark count");
    }
    out.bookmarks.reserve(bm_cnt);
    for (std::uint32_t i = 0U; i < bm_cnt; ++i) {
        BlackboxBookmark bm;
        if (!rd.u64(bm.bookmark_id) || !rd.u64(bm.sequence) || !rd.u64(bm.timestamp_ns) ||
            !rd.str(bm.label) || !rd.str(bm.category)) {
            return core::Status::failure(
                core::ErrorCode::InvalidArgument, "Truncated FVBB bookmark");
        }
        out.bookmarks.push_back(std::move(bm));
    }

    std::uint64_t stored_csum = 0U;
    if (rd.pos() != body_len || !rd.u64(stored_csum) || stored_csum != computed_csum) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument, "FVBB journal checksum mismatch");
    }
    if (!out.verify_chain_integrity()) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument, "FVBB chain-hash integrity failed");
    }
    return out;
}

std::vector<std::uint8_t> BlackboxRecorder::export_journal() const {
    return serialize_journal(snapshot_journal());
}

core::Status BlackboxRecorder::save_to_file(const std::string& file_path) const {
    const auto bytes = export_journal();
    std::ofstream ofs(file_path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        return core::Status::failure(core::ErrorCode::InternalError,
                                     "Failed to open Blackbox output file");
    }
    ofs.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    if (!ofs.good()) {
        return core::Status::failure(core::ErrorCode::InternalError,
                                     "Failed writing Blackbox journal to disk");
    }
    return core::Status::success();
}

core::Result<BlackboxJournal> BlackboxRecorder::load_from_file(const std::string& file_path) {
    std::ifstream ifs(file_path, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) {
        return core::Status::failure(
            core::ErrorCode::NotFound, "Unable to open Blackbox journal file");
    }
    const auto sz = ifs.tellg();
    if (sz <= 0) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument, "Empty Blackbox journal file");
    }
    ifs.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> buf(static_cast<std::size_t>(sz));
    if (!ifs.read(reinterpret_cast<char*>(buf.data()), sz)) {
        return core::Status::failure(
            core::ErrorCode::InternalError, "Failed reading Blackbox journal file");
    }
    return import_journal(buf);
}

std::size_t BlackboxRecorder::record_count() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return records_.size();
}

std::size_t BlackboxRecorder::keyframe_count() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<std::size_t>(
        std::count_if(records_.begin(), records_.end(),
                      [](const BlackboxRecord& r) { return r.is_keyframe; }));
}

std::size_t BlackboxRecorder::bookmark_count() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return bookmarks_.size();
}

std::uint64_t BlackboxRecorder::head_chain_hash() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return chain_hash_;
}

} // namespace firevision::digital_twin
