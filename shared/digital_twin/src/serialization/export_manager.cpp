#include "firevision/digital_twin/serialization/export_manager.hpp"

#include <algorithm>
#include <cstdint>
#include <iomanip>
#include <sstream>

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

std::string json_escape(const std::string& in) {
    std::string out;
    out.reserve(in.size() + 8U);
    for (const char c : in) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

std::string xml_escape(const std::string& in) {
    std::string out;
    out.reserve(in.size() + 8U);
    for (const char c : in) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&apos;"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

std::string color_to_css_rgb(const ColorRgba& c) {
    auto ch = [](float v) {
        const int iv = static_cast<int>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
        return iv;
    };
    std::ostringstream os;
    os << "rgb(" << ch(c.r) << "," << ch(c.g) << "," << ch(c.b) << ")";
    return os.str();
}

} // namespace

GpuBufferBundle::GpuBufferBundle(const GpuBufferBundle& other)
    : vertex_count(other.vertex_count), index_count(other.index_count) {
    copy_vec(vertex_floats, other.vertex_floats);
    copy_vec(indices, other.indices);
    copy_vec(vertex_node_ids, other.vertex_node_ids);
}

GpuBufferBundle& GpuBufferBundle::operator=(const GpuBufferBundle& other) {
    if (this == &other) {
        return *this;
    }
    vertex_count = other.vertex_count;
    index_count = other.index_count;
    copy_vec(vertex_floats, other.vertex_floats);
    copy_vec(indices, other.indices);
    copy_vec(vertex_node_ids, other.vertex_node_ids);
    return *this;
}

std::string ExportManager::export_svg_floor(const RenderSnapshot& snapshot,
                                            std::optional<std::uint64_t> floor_id,
                                            std::size_t width_px,
                                            std::size_t height_px) {
    const std::size_t w = std::max<std::size_t>(100U, width_px);
    const std::size_t h = std::max<std::size_t>(100U, height_px);

    double min_x = 1e9;
    double min_y = 1e9;
    double max_x = -1e9;
    double max_y = -1e9;
    bool has_bounds = false;

    for (const auto& mb : snapshot.meshes) {
        if (floor_id.has_value() && mb.floor_id != 0U && mb.floor_id != *floor_id) {
            continue;
        }
        for (const auto& v : mb.mesh.vertices) {
            min_x = std::min(min_x, static_cast<double>(v.x));
            min_y = std::min(min_y, static_cast<double>(v.y));
            max_x = std::max(max_x, static_cast<double>(v.x));
            max_y = std::max(max_y, static_cast<double>(v.y));
            has_bounds = true;
        }
    }
    for (const auto& ln : snapshot.lines) {
        min_x = std::min({min_x, ln.start.x, ln.end.x});
        min_y = std::min({min_y, ln.start.y, ln.end.y});
        max_x = std::max({max_x, ln.start.x, ln.end.x});
        max_y = std::max({max_y, ln.start.y, ln.end.y});
        has_bounds = true;
    }
    if (!has_bounds) {
        min_x = 0.0;
        min_y = 0.0;
        max_x = 20.0;
        max_y = 20.0;
    }
    const double span_x = std::max(1.0, max_x - min_x);
    const double span_y = std::max(1.0, max_y - min_y);
    const double pad = 40.0;
    const double sx = (static_cast<double>(w) - 2.0 * pad) / span_x;
    const double sy = (static_cast<double>(h) - 2.0 * pad) / span_y;
    const double scale = std::min(sx, sy);

    auto tx = [&](double x) { return pad + (x - min_x) * scale; };
    auto ty = [&](double y) { return static_cast<double>(h) - pad - (y - min_y) * scale; };

    std::ostringstream svg;
    svg << std::fixed << std::setprecision(2);
    svg << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << w << "\" height=\"" << h
        << "\" viewBox=\"0 0 " << w << " " << h << "\">\n";
    svg << "  <rect width=\"100%\" height=\"100%\" fill=\"#0B0F14\"/>\n";

    // Project mesh triangles for the selected floor
    for (const auto& mb : snapshot.meshes) {
        if (floor_id.has_value() && mb.floor_id != 0U && mb.floor_id != *floor_id) {
            continue;
        }
        const auto& verts = mb.mesh.vertices;
        const auto& idxs = mb.mesh.indices;
        for (std::size_t i = 0U; i + 2U < idxs.size(); i += 3U) {
            const auto i0 = idxs[i];
            const auto i1 = idxs[i + 1U];
            const auto i2 = idxs[i + 2U];
            if (i0 >= verts.size() || i1 >= verts.size() || i2 >= verts.size()) {
                continue;
            }
            const auto& v0 = verts[i0];
            const auto& v1 = verts[i1];
            const auto& v2 = verts[i2];
            svg << "  <polygon points=\""
                << tx(v0.x) << "," << ty(v0.y) << " "
                << tx(v1.x) << "," << ty(v1.y) << " "
                << tx(v2.x) << "," << ty(v2.y) << "\" "
                << "fill=\"" << color_to_css_rgb(v0.color) << "\" "
                << "fill-opacity=\"" << std::clamp(v0.color.a, 0.1f, 1.0f) << "\" "
                << "stroke=\"#1B222C\" stroke-width=\"0.6\"/>\n";
        }
    }

    // Lines
    for (const auto& ln : snapshot.lines) {
        svg << "  <line x1=\"" << tx(ln.start.x) << "\" y1=\"" << ty(ln.start.y) << "\" "
            << "x2=\"" << tx(ln.end.x) << "\" y2=\"" << ty(ln.end.y) << "\" "
            << "stroke=\"" << color_to_css_rgb(ln.color) << "\" "
            << "stroke-opacity=\"" << std::clamp(ln.color.a, 0.1f, 1.0f) << "\" "
            << "stroke-width=\"2\"/>\n";
    }

    // Labels
    for (const auto& lbl : snapshot.labels) {
        if (floor_id.has_value() && lbl.floor_id != 0U && lbl.floor_id != *floor_id) {
            continue;
        }
        svg << "  <text x=\"" << tx(lbl.world_position.x) << "\" y=\""
            << ty(lbl.world_position.y) << "\" fill=\"" << color_to_css_rgb(lbl.color)
            << "\" font-size=\"12\" font-family=\"monospace\">"
            << xml_escape(lbl.text) << "</text>\n";
    }

    svg << "</svg>\n";
    return svg.str();
}

std::string ExportManager::export_json_frame(const RenderSnapshot& snapshot) {
    return DigitalTwinBinaryCodec::to_json(snapshot);
}

std::string ExportManager::export_json_dashboard(const DashboardSnapshot& dashboard) {
    std::ostringstream os;
    os << "{";
    os << "\"snapshot_sequence\":" << dashboard.snapshot_sequence << ",";
    os << "\"active_page\":\"" << to_string(dashboard.active_page) << "\",";
    os << "\"active_theme\":\"" << to_string(dashboard.active_theme) << "\",";
    os << "\"replay_read_only\":" << (dashboard.replay_read_only ? "true" : "false") << ",";
    os << "\"simulated_mode\":" << (dashboard.simulated_mode ? "true" : "false") << ",";
    os << "\"building_id\":" << dashboard.building_id << ",";
    os << "\"bsm_version\":" << dashboard.bsm_version << ",";
    os << "\"overall_threat\":\"" << sensors::to_string(dashboard.overall_threat) << "\",";
    os << "\"total_sensors\":" << dashboard.total_sensors << ",";
    os << "\"active_alarms\":" << dashboard.active_alarms << ",";
    os << "\"total_occupants\":" << dashboard.total_occupants << ",";
    os << "\"active_firefighters\":" << dashboard.active_firefighters << ",";
    os << "\"unsafe_rooms\":" << dashboard.unsafe_rooms << ",";
    os << "\"active_missions\":" << dashboard.active_missions << ",";
    os << "\"panel_count\":" << dashboard.panels.size() << ",";
    os << "\"panels\":[";
    for (std::size_t i = 0U; i < dashboard.panels.size(); ++i) {
        const auto& p = dashboard.panels[i];
        if (i > 0U) {
            os << ",";
        }
        os << "{"
           << "\"id\":\"" << to_string(p.panel_id) << "\","
           << "\"title\":\"" << json_escape(p.title) << "\","
           << "\"badge\":\"" << json_escape(p.status_badge) << "\","
           << "\"summary\":\"" << json_escape(p.summary) << "\","
           << "\"items\":" << p.item_count
           << "}";
    }
    os << "],";
    os << "\"alert_count\":" << dashboard.alerts.size() << ",";
    os << "\"bookmark_count\":" << dashboard.bookmarks.size();
    os << "}";
    return os.str();
}

GpuBufferBundle ExportManager::export_gpu_buffers(const RenderSnapshot& snapshot) {
    GpuBufferBundle out;
    std::uint32_t base_vertex = 0U;
    for (const auto& mb : snapshot.meshes) {
        const auto& verts = mb.mesh.vertices;
        const auto& idxs = mb.mesh.indices;
        for (const auto& v : verts) {
            out.vertex_floats.push_back(v.x);
            out.vertex_floats.push_back(v.y);
            out.vertex_floats.push_back(v.z);
            out.vertex_floats.push_back(v.nx);
            out.vertex_floats.push_back(v.ny);
            out.vertex_floats.push_back(v.nz);
            out.vertex_floats.push_back(v.color.r);
            out.vertex_floats.push_back(v.color.g);
            out.vertex_floats.push_back(v.color.b);
            out.vertex_floats.push_back(v.color.a);
            out.vertex_node_ids.push_back(v.node_id);
        }
        for (const auto idx : idxs) {
            out.indices.push_back(base_vertex + idx);
        }
        base_vertex += static_cast<std::uint32_t>(verts.size());
    }
    out.vertex_count = out.vertex_node_ids.size();
    out.index_count = out.indices.size();
    return out;
}

} // namespace firevision::digital_twin
