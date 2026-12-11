#include "firevision/digital_twin/serialization/digital_twin_codec.hpp"

#include <cstring>
#include <sstream>

namespace firevision::digital_twin {

namespace {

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

void write_f32(std::vector<std::uint8_t>& out, float v) {
    std::uint32_t bits = 0U;
    std::memcpy(&bits, &v, sizeof(bits));
    write_u32(out, bits);
}

void write_f64(std::vector<std::uint8_t>& out, double v) {
    std::uint64_t bits = 0U;
    std::memcpy(&bits, &v, sizeof(bits));
    write_u64(out, bits);
}

void write_str(std::vector<std::uint8_t>& out, const std::string& s) {
    write_u32(out, static_cast<std::uint32_t>(s.size()));
    for (char c : s) {
        out.push_back(static_cast<std::uint8_t>(c));
    }
}

class Reader {
public:
    explicit Reader(const std::vector<std::uint8_t>& buf) : buf_(buf) {}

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

    [[nodiscard]] bool f32(float& v) noexcept {
        std::uint32_t bits = 0U;
        if (!u32(bits)) return false;
        std::memcpy(&v, &bits, sizeof(v));
        return true;
    }

    [[nodiscard]] bool f64(double& v) noexcept {
        std::uint64_t bits = 0U;
        if (!u64(bits)) return false;
        std::memcpy(&v, &bits, sizeof(v));
        return true;
    }

    [[nodiscard]] bool str(std::string& s) {
        std::uint32_t len = 0U;
        if (!u32(len) || len > 65536U || pos_ + len > buf_.size()) return false;
        s.assign(reinterpret_cast<const char*>(buf_.data() + pos_), len);
        pos_ += len;
        return true;
    }

    [[nodiscard]] std::size_t pos() const noexcept { return pos_; }

private:
    const std::vector<std::uint8_t>& buf_;
    std::size_t pos_{0U};
};

std::uint64_t fnv1a_64(const std::uint8_t* data, std::size_t len) noexcept {
    std::uint64_t h = 14695981039346656037ULL;
    for (std::size_t i = 0U; i < len; ++i) {
        h ^= static_cast<std::uint64_t>(data[i]);
        h *= 1099511628211ULL;
    }
    return h;
}

} // namespace

std::vector<std::uint8_t> DigitalTwinBinaryCodec::serialize_snapshot(
    const RenderSnapshot& s) {
    std::vector<std::uint8_t> out;
    out.reserve(4096U);

    write_u32(out, kDigitalTwinSceneMagic);
    write_u8(out, static_cast<std::uint8_t>(kDigitalTwinSceneVersion.major));
    write_u8(out, static_cast<std::uint8_t>(kDigitalTwinSceneVersion.minor));

    write_u64(out, s.frame_sequence);
    write_u64(out, s.building_id);
    write_u64(out, s.bsm_version);
    write_u64(out, s.map_revision);
    write_u64(out, s.generated_at.nanoseconds());
    write_u8(out, static_cast<std::uint8_t>(s.generated_at.domain()));

    write_u8(out, static_cast<std::uint8_t>(s.camera.mode));
    write_f64(out, s.camera.target.x);
    write_f64(out, s.camera.target.y);
    write_f64(out, s.camera.target.z);
    write_f64(out, s.camera.distance_m);
    write_f64(out, s.camera.yaw_deg);
    write_f64(out, s.camera.pitch_deg);
    write_f64(out, s.camera.fov_deg);
    write_f64(out, s.camera.ortho_half_height_m);
    write_f64(out, s.camera.aspect_ratio);
    write_f64(out, s.camera.explosion_gap_m);
    write_f64(out, s.camera.section_height_m);
    write_u8(out, s.camera.section_active ? 1U : 0U);
    write_u8(out, s.camera.reduced_motion ? 1U : 0U);

    write_u32(out, s.active_layer_mask);
    write_u8(out, s.active_floor_filter.has_value() ? 1U : 0U);
    write_u64(out, s.active_floor_filter.value_or(0U));
    write_u8(out, s.selected_node_id.has_value() ? 1U : 0U);
    write_u64(out, s.selected_node_id.value_or(0U));
    write_u8(out, s.degraded ? 1U : 0U);
    write_str(out, s.degraded_reason);

    write_u32(out, static_cast<std::uint32_t>(s.meshes.size()));
    for (const auto& mb : s.meshes) {
        write_u64(out, mb.node_id);
        write_u8(out, static_cast<std::uint8_t>(mb.entity.kind));
        write_u64(out, mb.entity.domain_id);
        write_u64(out, mb.entity.sub_id);
        write_u32(out, static_cast<std::uint32_t>(mb.layer));
        write_u64(out, mb.floor_id);
        write_u8(out, mb.selected ? 1U : 0U);
        write_u8(out, static_cast<std::uint8_t>(mb.epistemic));
        write_u32(out, static_cast<std::uint32_t>(mb.mesh.vertices.size()));
        for (const auto& v : mb.mesh.vertices) {
            write_f32(out, v.x);
            write_f32(out, v.y);
            write_f32(out, v.z);
            write_f32(out, v.nx);
            write_f32(out, v.ny);
            write_f32(out, v.nz);
            write_f32(out, v.color.r);
            write_f32(out, v.color.g);
            write_f32(out, v.color.b);
            write_f32(out, v.color.a);
            write_u64(out, v.node_id);
        }
        write_u32(out, static_cast<std::uint32_t>(mb.mesh.indices.size()));
        for (std::uint32_t idx : mb.mesh.indices) {
            write_u32(out, idx);
        }
    }

    write_u32(out, static_cast<std::uint32_t>(s.lines.size()));
    for (const auto& l : s.lines) {
        write_f64(out, l.start.x);
        write_f64(out, l.start.y);
        write_f64(out, l.start.z);
        write_f64(out, l.end.x);
        write_f64(out, l.end.y);
        write_f64(out, l.end.z);
        write_f32(out, l.color.r);
        write_f32(out, l.color.g);
        write_f32(out, l.color.b);
        write_f32(out, l.color.a);
        write_u64(out, l.node_id);
        write_u32(out, l.layer_mask);
    }

    write_u32(out, static_cast<std::uint32_t>(s.labels.size()));
    for (const auto& lbl : s.labels) {
        write_u64(out, lbl.node_id);
        write_u64(out, lbl.floor_id);
        write_f64(out, lbl.world_position.x);
        write_f64(out, lbl.world_position.y);
        write_f64(out, lbl.world_position.z);
        write_str(out, lbl.text);
        write_u8(out, static_cast<std::uint8_t>(lbl.epistemic));
        write_f32(out, lbl.color.r);
        write_f32(out, lbl.color.g);
        write_f32(out, lbl.color.b);
        write_f32(out, lbl.color.a);
    }

    write_u64(out, s.stats.visible_nodes);
    write_u64(out, s.stats.culled_nodes);
    write_u64(out, s.stats.total_vertices);
    write_u64(out, s.stats.total_triangles);
    write_u64(out, s.stats.total_lines);
    write_u64(out, s.stats.frame_build_ns);

    write_u64(out, fnv1a_64(out.data(), out.size()));
    return out;
}

core::Result<RenderSnapshot> DigitalTwinBinaryCodec::deserialize_snapshot(
    const std::vector<std::uint8_t>& bytes) {
    if (bytes.size() < 16U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "FVDT buffer too short");
    }
    const std::size_t payload_end = bytes.size() - 8U;
    std::uint64_t expected_ck = 0U;
    for (std::size_t i = payload_end; i < bytes.size(); ++i) {
        expected_ck = (expected_ck << 8U) | static_cast<std::uint64_t>(bytes[i]);
    }
    if (fnv1a_64(bytes.data(), payload_end) != expected_ck) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "FVDT checksum mismatch");
    }

    Reader rd(bytes);
    std::uint32_t magic = 0U;
    std::uint8_t maj = 0U;
    std::uint8_t minv = 0U;
    if (!rd.u32(magic) || magic != kDigitalTwinSceneMagic || !rd.u8(maj) || !rd.u8(minv)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid FVDT header");
    }

    RenderSnapshot s;
    std::uint64_t ts_ns = 0U;
    std::uint8_t ts_dom = 0U;
    std::uint8_t cam_mode = 0U;
    std::uint8_t sec_act = 0U;
    std::uint8_t red_mot = 0U;
    if (!rd.u64(s.frame_sequence) || !rd.u64(s.building_id) || !rd.u64(s.bsm_version) ||
        !rd.u64(s.map_revision) || !rd.u64(ts_ns) || !rd.u8(ts_dom) || !rd.u8(cam_mode) ||
        !rd.f64(s.camera.target.x) || !rd.f64(s.camera.target.y) || !rd.f64(s.camera.target.z) ||
        !rd.f64(s.camera.distance_m) || !rd.f64(s.camera.yaw_deg) ||
        !rd.f64(s.camera.pitch_deg) || !rd.f64(s.camera.fov_deg) ||
        !rd.f64(s.camera.ortho_half_height_m) || !rd.f64(s.camera.aspect_ratio) ||
        !rd.f64(s.camera.explosion_gap_m) || !rd.f64(s.camera.section_height_m) ||
        !rd.u8(sec_act) || !rd.u8(red_mot)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated FVDT metadata");
    }
    s.generated_at = time::Timestamp{ts_ns, static_cast<time::ClockDomain>(ts_dom)};
    s.camera.mode = static_cast<TwinViewMode>(cam_mode);
    s.camera.section_active = (sec_act != 0U);
    s.camera.reduced_motion = (red_mot != 0U);

    std::uint8_t has_ff = 0U;
    std::uint64_t ff_val = 0U;
    std::uint8_t has_sel = 0U;
    std::uint64_t sel_val = 0U;
    std::uint8_t deg = 0U;
    if (!rd.u32(s.active_layer_mask) || !rd.u8(has_ff) || !rd.u64(ff_val) || !rd.u8(has_sel) ||
        !rd.u64(sel_val) || !rd.u8(deg) || !rd.str(s.degraded_reason)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated FVDT state");
    }
    if (has_ff != 0U) s.active_floor_filter = ff_val;
    if (has_sel != 0U) s.selected_node_id = sel_val;
    s.degraded = (deg != 0U);

    std::uint32_t mc = 0U;
    if (!rd.u32(mc) || mc > 65536U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid FVDT mesh count");
    }
    s.meshes.resize(mc);
    for (std::uint32_t i = 0U; i < mc; ++i) {
        auto& mb = s.meshes[i];
        std::uint8_t ek = 0U;
        std::uint32_t lm = 0U;
        std::uint8_t sel = 0U;
        std::uint8_t ep = 0U;
        std::uint32_t vc = 0U;
        if (!rd.u64(mb.node_id) || !rd.u8(ek) || !rd.u64(mb.entity.domain_id) ||
            !rd.u64(mb.entity.sub_id) || !rd.u32(lm) || !rd.u64(mb.floor_id) || !rd.u8(sel) ||
            !rd.u8(ep) || !rd.u32(vc) || vc > 2000000U) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid FVDT mesh");
        }
        mb.entity.kind = static_cast<EntityKind>(ek);
        mb.layer = static_cast<TwinLayer>(lm);
        mb.selected = (sel != 0U);
        mb.epistemic = static_cast<EpistemicVisualStatus>(ep);
        mb.mesh.vertices.resize(vc);
        for (std::uint32_t j = 0U; j < vc; ++j) {
            auto& v = mb.mesh.vertices[j];
            if (!rd.f32(v.x) || !rd.f32(v.y) || !rd.f32(v.z) || !rd.f32(v.nx) ||
                !rd.f32(v.ny) || !rd.f32(v.nz) || !rd.f32(v.color.r) || !rd.f32(v.color.g) ||
                !rd.f32(v.color.b) || !rd.f32(v.color.a) || !rd.u64(v.node_id)) {
                return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated FVDT vertex");
            }
        }
        std::uint32_t ic = 0U;
        if (!rd.u32(ic) || ic > 6000000U) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid FVDT index count");
        }
        mb.mesh.indices.resize(ic);
        for (std::uint32_t j = 0U; j < ic; ++j) {
            if (!rd.u32(mb.mesh.indices[j])) {
                return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated FVDT index");
            }
        }
    }

    std::uint32_t lc = 0U;
    if (!rd.u32(lc) || lc > 500000U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid FVDT line count");
    }
    s.lines.resize(lc);
    for (std::uint32_t i = 0U; i < lc; ++i) {
        auto& l = s.lines[i];
        if (!rd.f64(l.start.x) || !rd.f64(l.start.y) || !rd.f64(l.start.z) ||
            !rd.f64(l.end.x) || !rd.f64(l.end.y) || !rd.f64(l.end.z) ||
            !rd.f32(l.color.r) || !rd.f32(l.color.g) || !rd.f32(l.color.b) ||
            !rd.f32(l.color.a) || !rd.u64(l.node_id) || !rd.u32(l.layer_mask)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated FVDT line");
        }
    }

    std::uint32_t lbc = 0U;
    if (!rd.u32(lbc) || lbc > 65536U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid FVDT label count");
    }
    s.labels.resize(lbc);
    for (std::uint32_t i = 0U; i < lbc; ++i) {
        auto& lbl = s.labels[i];
        std::uint8_t ep = 0U;
        if (!rd.u64(lbl.node_id) || !rd.u64(lbl.floor_id) || !rd.f64(lbl.world_position.x) ||
            !rd.f64(lbl.world_position.y) || !rd.f64(lbl.world_position.z) ||
            !rd.str(lbl.text) || !rd.u8(ep) || !rd.f32(lbl.color.r) || !rd.f32(lbl.color.g) ||
            !rd.f32(lbl.color.b) || !rd.f32(lbl.color.a)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated FVDT label");
        }
        lbl.epistemic = static_cast<EpistemicVisualStatus>(ep);
    }

    if (!rd.u64(s.stats.visible_nodes) || !rd.u64(s.stats.culled_nodes) ||
        !rd.u64(s.stats.total_vertices) || !rd.u64(s.stats.total_triangles) ||
        !rd.u64(s.stats.total_lines) || !rd.u64(s.stats.frame_build_ns) ||
        rd.pos() != payload_end) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "FVDT trailing mismatch");
    }
    return s;
}

std::string DigitalTwinBinaryCodec::to_json(const RenderSnapshot& s) {
    std::ostringstream os;
    os << "{\"frame_sequence\":" << s.frame_sequence
       << ",\"building_id\":" << s.building_id
       << ",\"bsm_version\":" << s.bsm_version
       << ",\"map_revision\":" << s.map_revision
       << ",\"view_mode\":\"" << to_string(s.camera.mode) << "\""
       << ",\"meshes\":" << s.meshes.size()
       << ",\"triangles\":" << s.stats.total_triangles
       << ",\"lines\":" << s.lines.size()
       << ",\"labels\":" << s.labels.size()
       << ",\"degraded\":" << (s.degraded ? "true" : "false") << "}";
    return os.str();
}

} // namespace firevision::digital_twin
