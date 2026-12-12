#include "firevision/mission/domain/mission_codec.hpp"

#include <cmath>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <utility>

namespace firevision::mission {

namespace {

constexpr std::uint32_t kMaxEncodedCount = 100000U;

template <typename T>
void copy_vec(std::vector<T>& dst, const std::vector<T>& src) {
    dst.clear();
    dst.reserve(src.size());
    for (const auto& item : src) {
        dst.push_back(item);
    }
}

std::uint64_t fnv1a_bytes(const std::uint8_t* data, std::size_t len) noexcept {
    std::uint64_t h = 14695981039346656037ULL;
    for (std::size_t i = 0U; i < len; ++i) {
        h ^= static_cast<std::uint64_t>(data[i]);
        h *= 1099511628211ULL;
    }
    return h;
}

void w_u8(std::vector<std::uint8_t>& o, std::uint8_t v) { o.push_back(v); }
void w_bool(std::vector<std::uint8_t>& o, bool v) { o.push_back(v ? 1U : 0U); }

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

void w_f64(std::vector<std::uint8_t>& o, double v) {
    std::uint64_t bits = 0ULL;
    std::memcpy(&bits, &v, sizeof(bits));
    w_u64(o, bits);
}

void w_str(std::vector<std::uint8_t>& o, const std::string& s) {
    w_u32(o, static_cast<std::uint32_t>(s.size()));
    o.insert(o.end(), s.begin(), s.end());
}

void w_ts(std::vector<std::uint8_t>& o, const time::Timestamp& ts) {
    w_u64(o, ts.nanoseconds());
    w_u8(o, static_cast<std::uint8_t>(ts.domain()));
}

void w_decision(std::vector<std::uint8_t>& o, const MissionDecision& d) {
    w_u64(o, d.decision_id);
    w_f64(o, d.confidence_score);
    w_u32(o, static_cast<std::uint32_t>(d.evidence_list.size()));
    for (const auto& ev : d.evidence_list) w_str(o, ev);
    w_u32(o, static_cast<std::uint32_t>(d.supporting_sensors.size()));
    for (const auto sid : d.supporting_sensors) w_u64(o, sid);
    w_u32(o, static_cast<std::uint32_t>(d.supporting_hazards.size()));
    for (const auto hid : d.supporting_hazards) w_u64(o, hid);
    w_u32(o, static_cast<std::uint32_t>(d.reason_codes.size()));
    for (const auto& rc : d.reason_codes) {
        w_str(o, rc.reason_code);
        w_str(o, rc.summary);
        w_str(o, rc.category);
    }
    w_ts(o, d.decision_timestamp);
    w_u64(o, d.decision_version);
    w_str(o, d.decision_source);
}

struct MissionBinReader {
    const std::vector<std::uint8_t>& buf;
    std::size_t off{0U};

    [[nodiscard]] bool has(std::size_t n) const noexcept { return off + n <= buf.size(); }

    bool r_u8(std::uint8_t& out) noexcept {
        if (!has(1U)) return false;
        out = buf[off++];
        return true;
    }
    bool r_bool(bool& out) noexcept {
        std::uint8_t v = 0U;
        if (!r_u8(v)) return false;
        out = (v != 0U);
        return true;
    }
    bool r_u16(std::uint16_t& out) noexcept {
        if (!has(2U)) return false;
        out = static_cast<std::uint16_t>((static_cast<std::uint16_t>(buf[off]) << 8U) |
                                         static_cast<std::uint16_t>(buf[off + 1U]));
        off += 2U;
        return true;
    }
    bool r_u32(std::uint32_t& out) noexcept {
        if (!has(4U)) return false;
        out = 0U;
        for (std::size_t i = 0U; i < 4U; ++i) {
            out = (out << 8U) | static_cast<std::uint32_t>(buf[off + i]);
        }
        off += 4U;
        return true;
    }
    bool r_u64(std::uint64_t& out) noexcept {
        if (!has(8U)) return false;
        out = 0ULL;
        for (std::size_t i = 0U; i < 8U; ++i) {
            out = (out << 8ULL) | static_cast<std::uint64_t>(buf[off + i]);
        }
        off += 8U;
        return true;
    }
    bool r_i64(std::int64_t& out) noexcept {
        std::uint64_t u = 0ULL;
        if (!r_u64(u)) return false;
        out = static_cast<std::int64_t>(u);
        return true;
    }
    bool r_f64(double& out) noexcept {
        std::uint64_t bits = 0ULL;
        if (!r_u64(bits)) return false;
        std::memcpy(&out, &bits, sizeof(out));
        return true;
    }
    bool r_str(std::string& out) {
        std::uint32_t len = 0U;
        if (!r_u32(len) || len > kMaxEncodedCount || !has(len)) return false;
        out.assign(reinterpret_cast<const char*>(buf.data() + off), len);
        off += len;
        return true;
    }
    bool r_ts(time::Timestamp& ts) noexcept {
        std::uint64_t ns = 0ULL;
        std::uint8_t dom = 0U;
        if (!r_u64(ns) || !r_u8(dom) || dom > 1U) return false;
        ts = time::Timestamp(ns, static_cast<time::ClockDomain>(dom));
        return true;
    }
    bool r_decision(MissionDecision& d) {
        std::uint32_t ev_n = 0U, s_n = 0U, h_n = 0U, rc_n = 0U;
        if (!r_u64(d.decision_id) || !r_f64(d.confidence_score) || !r_u32(ev_n) ||
            ev_n > kMaxEncodedCount) {
            return false;
        }
        d.evidence_list.resize(ev_n);
        for (auto& s : d.evidence_list) {
            if (!r_str(s)) return false;
        }
        if (!r_u32(s_n) || s_n > kMaxEncodedCount) return false;
        d.supporting_sensors.resize(s_n);
        for (auto& v : d.supporting_sensors) {
            if (!r_u64(v)) return false;
        }
        if (!r_u32(h_n) || h_n > kMaxEncodedCount) return false;
        d.supporting_hazards.resize(h_n);
        for (auto& v : d.supporting_hazards) {
            if (!r_u64(v)) return false;
        }
        if (!r_u32(rc_n) || rc_n > kMaxEncodedCount) return false;
        d.reason_codes.resize(rc_n);
        for (auto& rc : d.reason_codes) {
            if (!r_str(rc.reason_code) || !r_str(rc.summary) || !r_str(rc.category)) return false;
        }
        return r_ts(d.decision_timestamp) && r_u64(d.decision_version) && r_str(d.decision_source);
    }
};

bool dfs_cycle(std::uint64_t u,
               const std::map<std::uint64_t, std::vector<std::uint64_t>>& adj,
               std::map<std::uint64_t, int>& color) {
    color[u] = 1;
    const auto it = adj.find(u);
    if (it != adj.end()) {
        for (const auto v : it->second) {
            const int c = color[v];
            if (c == 1) return true;
            if (c == 0 && dfs_cycle(v, adj, color)) return true;
        }
    }
    color[u] = 2;
    return false;
}

} // namespace

MissionValidationReport::MissionValidationReport(const MissionValidationReport& other)
    : valid(other.valid) {
    copy_vec(errors, other.errors);
    copy_vec(warnings, other.warnings);
}

MissionValidationReport& MissionValidationReport::operator=(
    const MissionValidationReport& other) {
    if (this == &other) {
        return *this;
    }
    valid = other.valid;
    copy_vec(errors, other.errors);
    copy_vec(warnings, other.warnings);
    return *this;
}

MissionValidationReport MissionValidator::validate_graph(const MissionGraph& graph) {
    MissionValidationReport rep{};
    std::set<std::uint64_t> node_ids;
    std::map<std::uint64_t, std::vector<std::uint64_t>> adj;

    for (const auto& nid : graph.nodes) {
        if (!nid.is_valid()) {
            rep.errors.push_back("MissionGraph contains invalid MissionID 0");
            continue;
        }
        if (!node_ids.insert(nid.value()).second) {
            rep.errors.push_back("Duplicate MissionID in MissionGraph: " +
                                 std::to_string(nid.value()));
        }
    }

    for (const auto& e : graph.edges) {
        const auto from = e.from_mission_id.value();
        const auto to = e.to_mission_id.value();
        if (from == 0U || to == 0U) {
            rep.errors.push_back("MissionDependency edge references invalid MissionID 0");
            continue;
        }
        if (from == to) {
            rep.errors.push_back("Self-dependency detected on MissionID " + std::to_string(from));
        }
        if (node_ids.find(from) == node_ids.end() || node_ids.find(to) == node_ids.end()) {
            rep.errors.push_back("MissionDependency references unknown node (" +
                                 std::to_string(from) + " -> " + std::to_string(to) + ")");
        }
        adj[from].push_back(to);
    }

    std::map<std::uint64_t, int> color;
    for (const auto nid : node_ids) {
        if (color[nid] == 0 && dfs_cycle(nid, adj, color)) {
            rep.errors.push_back("Circular dependency detected in MissionGraph at MissionID " +
                                 std::to_string(nid));
            break;
        }
    }

    rep.valid = rep.errors.empty();
    return rep;
}

MissionValidationReport MissionValidator::validate_decision(const MissionDecision& d) {
    MissionValidationReport rep{};
    if (!std::isfinite(d.confidence_score) || d.confidence_score < 0.0 ||
        d.confidence_score > 1.0) {
        rep.errors.push_back("MissionDecision confidence_score must be in [0.0, 1.0]");
    }
    if (d.reason_codes.empty()) {
        rep.errors.push_back("MissionDecision must carry at least one reason_code");
    }
    if (d.evidence_list.empty()) {
        rep.errors.push_back("MissionDecision must carry non-empty evidence_list");
    }
    if (d.decision_source.empty()) {
        rep.errors.push_back("MissionDecision decision_source must be non-empty");
    }
    rep.valid = rep.errors.empty();
    return rep;
}

MissionValidationReport MissionValidator::validate_mission(const MissionState& m) {
    MissionValidationReport rep{};
    if (!m.mission_id.is_valid()) {
        rep.errors.push_back("MissionState requires valid non-zero mission_id");
    }
    if (m.objective.title.empty()) {
        rep.errors.push_back("MissionState objective title must be non-empty");
    }
    if (m.metadata.environment_tag.empty()) {
        rep.errors.push_back("MissionState environment_tag must be non-empty");
    }
    const auto drep = validate_decision(m.decision);
    for (const auto& e : drep.errors) {
        rep.errors.push_back("Mission " + std::to_string(m.mission_id.value()) + ": " + e);
    }
    rep.valid = rep.errors.empty();
    return rep;
}

MissionValidationReport MissionValidator::validate_recommendation(
    const MissionRecommendation& r) {
    MissionValidationReport rep{};
    if (r.recommendation_id == 0U) {
        rep.errors.push_back("MissionRecommendation requires non-zero recommendation_id");
    }
    if (!r.command.advisory_only) {
        rep.errors.push_back("MissionRecommendation command must keep advisory_only == true");
    }
    if (r.reason.empty() || r.reason_codes.empty() || r.evidence_list.empty()) {
        rep.errors.push_back("MissionRecommendation must include reason, reason_codes, and evidence");
    }
    if (!std::isfinite(r.confidence) || r.confidence < 0.0 || r.confidence > 1.0) {
        rep.errors.push_back("MissionRecommendation confidence must be in [0.0, 1.0]");
    }
    rep.valid = rep.errors.empty();
    return rep;
}

MissionValidationReport MissionValidator::validate_snapshot(const MissionSnapshot& snap) {
    MissionValidationReport rep{};
    const auto grep = validate_graph(snap.graph);
    for (const auto& e : grep.errors) rep.errors.push_back(e);
    for (const auto& m : snap.mission_list) {
        const auto mrep = validate_mission(m);
        for (const auto& e : mrep.errors) rep.errors.push_back(e);
    }
    for (const auto& rec : snap.recommendation_list) {
        const auto rrep = validate_recommendation(rec);
        for (const auto& e : rrep.errors) rep.errors.push_back(e);
    }
    rep.valid = rep.errors.empty();
    return rep;
}

std::vector<std::uint8_t> MissionCodec::serialize_binary(const MissionSnapshot& s) {
    std::vector<std::uint8_t> o;
    w_u32(o, kMissionDomainMagic);
    w_u16(o, kMissionContractVersion.major);
    w_u16(o, kMissionContractVersion.minor);
    w_u16(o, kMissionContractVersion.patch);

    w_u64(o, s.versions.mission_version);
    w_u64(o, s.versions.assignment_version);
    w_u64(o, s.versions.route_version);
    w_u64(o, s.versions.decision_version);
    w_u64(o, s.versions.recommendation_version);
    w_u64(o, s.versions.snapshot_version);
    w_ts(o, s.timestamp);
    w_u64(o, s.simulation_tick);
    w_str(o, s.environment_tag);
    w_f64(o, s.average_confidence);

    w_bool(o, s.replay_metadata.replay_mode_read_only);
    w_str(o, s.replay_metadata.source_trace_id);
    w_u64(o, s.replay_metadata.replay_tick);
    w_u64(o, s.replay_metadata.total_recorded_ticks);
    w_f64(o, s.replay_metadata.replay_rate);
    w_bool(o, s.replay_metadata.integrity_verified);

    w_u64(o, s.graph.graph_version);
    w_u32(o, static_cast<std::uint32_t>(s.graph.nodes.size()));
    for (const auto& n : s.graph.nodes) w_u64(o, n.value());
    w_u32(o, static_cast<std::uint32_t>(s.graph.edges.size()));
    for (const auto& e : s.graph.edges) {
        w_u64(o, e.from_mission_id.value());
        w_u64(o, e.to_mission_id.value());
        w_u8(o, static_cast<std::uint8_t>(e.kind));
        w_str(o, e.rationale);
    }

    w_u32(o, static_cast<std::uint32_t>(s.mission_list.size()));
    for (const auto& m : s.mission_list) {
        w_u64(o, m.mission_id.value());
        w_u64(o, m.parent_mission_id.value());
        w_u8(o, static_cast<std::uint8_t>(m.kind));
        w_u8(o, static_cast<std::uint8_t>(m.priority));
        w_u8(o, static_cast<std::uint8_t>(m.status));
        w_u64(o, m.version);
        w_str(o, m.objective.title);
        w_str(o, m.objective.description);
        w_u64(o, m.objective.target_floor_id.value());
        w_u64(o, m.objective.target_room_id.value());
        w_f64(o, m.objective.target_duration_s);
        w_f64(o, m.progress.completion_ratio);
        w_f64(o, m.risk.composite_risk);
        w_f64(o, m.score.overall_score);
        w_decision(o, m.decision);
        w_u64(o, m.metadata.creation_tick);
        w_str(o, m.metadata.decision_source);
        w_str(o, m.metadata.environment_tag);
    }

    w_u32(o, static_cast<std::uint32_t>(s.assignments.size()));
    for (const auto& a : s.assignments) {
        w_u64(o, a.assignment_id);
        w_u64(o, a.mission_id.value());
        w_u64(o, a.primary_firefighter_id.value());
        w_u64(o, a.rit_firefighter_id.value());
        w_str(o, a.team_callsign);
        w_u64(o, a.assignment_version);
        w_f64(o, a.estimated_scba_margin_s);
        w_str(o, a.rationale);
    }

    w_u32(o, static_cast<std::uint32_t>(s.recommendation_list.size()));
    for (const auto& rec : s.recommendation_list) {
        w_u64(o, rec.recommendation_id);
        w_u8(o, static_cast<std::uint8_t>(rec.kind));
        w_u64(o, rec.command.command_id);
        w_u8(o, static_cast<std::uint8_t>(rec.command.kind));
        w_u64(o, rec.command.target_floor_id.value());
        w_u64(o, rec.command.target_room_id.value());
        w_u64(o, rec.command.target_zone_id.value());
        w_bool(o, rec.command.advisory_only);
        w_str(o, rec.reason);
        w_f64(o, rec.confidence);
        w_u8(o, static_cast<std::uint8_t>(rec.priority));
        w_u64(o, rec.recommendation_version);
        w_bool(o, rec.acknowledged);
        w_u32(o, static_cast<std::uint32_t>(rec.evidence_list.size()));
        for (const auto& ev : rec.evidence_list) w_str(o, ev);
        w_u32(o, static_cast<std::uint32_t>(rec.reason_codes.size()));
        for (const auto& rc : rec.reason_codes) {
            w_str(o, rc.reason_code);
            w_str(o, rc.summary);
            w_str(o, rc.category);
        }
    }

    w_u64(o, s.statistics.total_missions);
    w_u64(o, s.statistics.active_missions);
    w_u64(o, s.statistics.completed_missions);
    w_u64(o, s.statistics.failed_missions);
    w_u64(o, s.statistics.blocked_missions);
    w_u64(o, s.statistics.replanned_missions);
    w_u64(o, s.statistics.critical_victims);
    w_u64(o, s.statistics.assigned_responders);
    w_f64(o, s.statistics.average_confidence);
    w_f64(o, s.statistics.last_update_duration_us);

    w_u64(o, fnv1a_bytes(o.data(), o.size()));
    return o;
}

core::Result<MissionSnapshot> MissionCodec::deserialize_binary(
    const std::vector<std::uint8_t>& bytes) {
    if (bytes.size() < 12U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "FVMN buffer truncated");
    }
    const std::size_t body_len = bytes.size() - 8U;
    MissionBinReader tail{bytes, body_len};
    std::uint64_t expected_sum = 0ULL;
    if (!tail.r_u64(expected_sum) || fnv1a_bytes(bytes.data(), body_len) != expected_sum) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "FVMN checksum mismatch");
    }

    MissionBinReader r{bytes, 0U};
    std::uint32_t magic = 0U;
    std::uint16_t maj = 0U, min_v = 0U, pat = 0U;
    if (!r.r_u32(magic) || magic != kMissionDomainMagic || !r.r_u16(maj) || !r.r_u16(min_v) ||
        !r.r_u16(pat)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid FVMN header");
    }

    MissionSnapshot s{};
    if (!r.r_u64(s.versions.mission_version) || !r.r_u64(s.versions.assignment_version) ||
        !r.r_u64(s.versions.route_version) || !r.r_u64(s.versions.decision_version) ||
        !r.r_u64(s.versions.recommendation_version) || !r.r_u64(s.versions.snapshot_version) ||
        !r.r_ts(s.timestamp) || !r.r_u64(s.simulation_tick) || !r.r_str(s.environment_tag) ||
        !r.r_f64(s.average_confidence) ||
        !r.r_bool(s.replay_metadata.replay_mode_read_only) ||
        !r.r_str(s.replay_metadata.source_trace_id) || !r.r_u64(s.replay_metadata.replay_tick) ||
        !r.r_u64(s.replay_metadata.total_recorded_ticks) || !r.r_f64(s.replay_metadata.replay_rate) ||
        !r.r_bool(s.replay_metadata.integrity_verified)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated FVMN metadata");
    }

    std::uint32_t gn_n = 0U, ge_n = 0U;
    if (!r.r_u64(s.graph.graph_version) || !r.r_u32(gn_n) || gn_n > kMaxEncodedCount) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid FVMN graph");
    }
    s.graph.nodes.reserve(gn_n);
    for (std::uint32_t i = 0U; i < gn_n; ++i) {
        std::uint64_t nid = 0U;
        if (!r.r_u64(nid)) return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated node");
        s.graph.nodes.emplace_back(nid);
    }
    if (!r.r_u32(ge_n) || ge_n > kMaxEncodedCount) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid FVMN edge count");
    }
    s.graph.edges.resize(ge_n);
    for (auto& e : s.graph.edges) {
        std::uint64_t u = 0U, v = 0U;
        std::uint8_t k = 0U;
        if (!r.r_u64(u) || !r.r_u64(v) || !r.r_u8(k) || !r.r_str(e.rationale)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated FVMN edge");
        }
        e.from_mission_id = MissionID(u);
        e.to_mission_id = MissionID(v);
        e.kind = static_cast<MissionDependencyKind>(k);
    }

    std::uint32_t m_n = 0U;
    if (!r.r_u32(m_n) || m_n > kMaxEncodedCount) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid FVMN mission count");
    }
    s.mission_list.resize(m_n);
    for (auto& m : s.mission_list) {
        std::uint64_t mid = 0U, pid = 0U, fid = 0U, rid = 0U;
        std::uint8_t ku = 0U, pu = 0U, su = 0U;
        if (!r.r_u64(mid) || !r.r_u64(pid) || !r.r_u8(ku) || !r.r_u8(pu) || !r.r_u8(su) ||
            !r.r_u64(m.version) || !r.r_str(m.objective.title) ||
            !r.r_str(m.objective.description) || !r.r_u64(fid) || !r.r_u64(rid) ||
            !r.r_f64(m.objective.target_duration_s) || !r.r_f64(m.progress.completion_ratio) ||
            !r.r_f64(m.risk.composite_risk) || !r.r_f64(m.score.overall_score) ||
            !r.r_decision(m.decision) || !r.r_u64(m.metadata.creation_tick) ||
            !r.r_str(m.metadata.decision_source) || !r.r_str(m.metadata.environment_tag)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated FVMN mission");
        }
        m.mission_id = MissionID(mid);
        m.parent_mission_id = MissionID(pid);
        m.kind = static_cast<MissionKind>(ku);
        m.priority = static_cast<MissionPriority>(pu);
        m.status = static_cast<MissionStatus>(su);
        m.objective.target_floor_id = domain::ids::FloorId(fid);
        m.objective.target_room_id = domain::ids::RoomId(rid);
    }

    std::uint32_t a_n = 0U;
    if (!r.r_u32(a_n) || a_n > kMaxEncodedCount) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid FVMN assignment count");
    }
    s.assignments.resize(a_n);
    for (auto& a : s.assignments) {
        std::uint64_t mid = 0U, pf = 0U, rf = 0U;
        if (!r.r_u64(a.assignment_id) || !r.r_u64(mid) || !r.r_u64(pf) || !r.r_u64(rf) ||
            !r.r_str(a.team_callsign) || !r.r_u64(a.assignment_version) ||
            !r.r_f64(a.estimated_scba_margin_s) || !r.r_str(a.rationale)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated assignment");
        }
        a.mission_id = MissionID(mid);
        a.primary_firefighter_id = domain::ids::FirefighterId(pf);
        a.rit_firefighter_id = domain::ids::FirefighterId(rf);
    }

    std::uint32_t rec_n = 0U;
    if (!r.r_u32(rec_n) || rec_n > kMaxEncodedCount) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid FVMN recommendation count");
    }
    s.recommendation_list.resize(rec_n);
    for (auto& rec : s.recommendation_list) {
        std::uint8_t ku = 0U, cku = 0U, pu = 0U;
        std::uint64_t fid = 0U, rid = 0U, zid = 0U;
        std::uint32_t ev_n = 0U, rc_n = 0U;
        if (!r.r_u64(rec.recommendation_id) || !r.r_u8(ku) || !r.r_u64(rec.command.command_id) ||
            !r.r_u8(cku) || !r.r_u64(fid) || !r.r_u64(rid) || !r.r_u64(zid) ||
            !r.r_bool(rec.command.advisory_only) || !r.r_str(rec.reason) ||
            !r.r_f64(rec.confidence) || !r.r_u8(pu) || !r.r_u64(rec.recommendation_version) ||
            !r.r_bool(rec.acknowledged) || !r.r_u32(ev_n) || ev_n > kMaxEncodedCount) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated recommendation");
        }
        rec.kind = static_cast<CommandRecommendationKind>(ku);
        rec.command.kind = static_cast<CommandRecommendationKind>(cku);
        rec.command.target_floor_id = domain::ids::FloorId(fid);
        rec.command.target_room_id = domain::ids::RoomId(rid);
        rec.command.target_zone_id = domain::ids::ZoneId(zid);
        rec.priority = static_cast<MissionPriority>(pu);
        rec.evidence_list.resize(ev_n);
        for (auto& ev : rec.evidence_list) {
            if (!r.r_str(ev)) return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated rec evidence");
        }
        if (!r.r_u32(rc_n) || rc_n > kMaxEncodedCount) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid rec reason count");
        }
        rec.reason_codes.resize(rc_n);
        for (auto& rc : rec.reason_codes) {
            if (!r.r_str(rc.reason_code) || !r.r_str(rc.summary) || !r.r_str(rc.category)) {
                return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated rec reason");
            }
        }
    }

    std::uint64_t u_vals[8]{};
    for (auto& uv : u_vals) {
        if (!r.r_u64(uv)) return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated statistics");
    }
    s.statistics.total_missions = static_cast<std::size_t>(u_vals[0]);
    s.statistics.active_missions = static_cast<std::size_t>(u_vals[1]);
    s.statistics.completed_missions = static_cast<std::size_t>(u_vals[2]);
    s.statistics.failed_missions = static_cast<std::size_t>(u_vals[3]);
    s.statistics.blocked_missions = static_cast<std::size_t>(u_vals[4]);
    s.statistics.replanned_missions = static_cast<std::size_t>(u_vals[5]);
    s.statistics.critical_victims = static_cast<std::size_t>(u_vals[6]);
    s.statistics.assigned_responders = static_cast<std::size_t>(u_vals[7]);
    if (!r.r_f64(s.statistics.average_confidence) ||
        !r.r_f64(s.statistics.last_update_duration_us)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated statistics floats");
    }
    if (r.off != body_len) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Trailing FVMN bytes");
    }
    return s;
}

std::string MissionCodec::to_json(const MissionSnapshot& s) {
    std::ostringstream os;
    os << "{\"snapshot_version\":" << s.versions.snapshot_version
       << ",\"mission_version\":" << s.versions.mission_version
       << ",\"simulation_tick\":" << s.simulation_tick
       << ",\"environment_tag\":\"" << s.environment_tag << "\""
       << ",\"missions\":" << s.mission_list.size()
       << ",\"assignments\":" << s.assignments.size()
       << ",\"recommendations\":" << s.recommendation_list.size()
       << ",\"replay_read_only\":" << (s.replay_metadata.replay_mode_read_only ? "true" : "false")
       << ",\"average_confidence\":" << s.average_confidence << "}";
    return os.str();
}

core::Status MissionCodec::save_binary_file(const MissionSnapshot& snapshot,
                                            const std::string& file_path) {
    std::ofstream ofs(file_path, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        return core::Status::failure(core::ErrorCode::InternalError,
                                     "Unable to open FVMN file for writing");
    }
    const auto bytes = serialize_binary(snapshot);
    ofs.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    return ofs ? core::Status::success()
               : core::Status::failure(core::ErrorCode::InternalError, "Failed writing FVMN file");
}

core::Result<MissionSnapshot> MissionCodec::load_binary_file(const std::string& file_path) {
    std::ifstream ifs(file_path, std::ios::binary | std::ios::ate);
    if (!ifs) {
        return core::Status::failure(core::ErrorCode::NotFound, "Unable to open FVMN file");
    }
    const auto sz = ifs.tellg();
    if (sz <= 0) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Empty FVMN file");
    }
    std::vector<std::uint8_t> buf(static_cast<std::size_t>(sz));
    ifs.seekg(0, std::ios::beg);
    ifs.read(reinterpret_cast<char*>(buf.data()), sz);
    if (!ifs) {
        return core::Status::failure(core::ErrorCode::InternalError, "Failed reading FVMN file");
    }
    return deserialize_binary(buf);
}

} // namespace firevision::mission
