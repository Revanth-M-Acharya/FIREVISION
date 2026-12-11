#include "firevision/digital_twin/digital_twin_types.hpp"

#include <cmath>

namespace firevision::digital_twin {

namespace {

bool approx_eq(double a, double b) noexcept { return std::fabs(a - b) <= 1e-9; }

geometry::Vector3D normalize_vec(geometry::Vector3D v) noexcept {
    const double len = std::sqrt(v.dx * v.dx + v.dy * v.dy + v.dz * v.dz);
    if (len <= 1e-12) {
        return geometry::Vector3D{0.0, 0.0, 1.0};
    }
    return geometry::Vector3D{v.dx / len, v.dy / len, v.dz / len};
}

geometry::Vector3D cross_vec(geometry::Vector3D a, geometry::Vector3D b) noexcept {
    return geometry::Vector3D{
        a.dy * b.dz - a.dz * b.dy,
        a.dz * b.dx - a.dx * b.dz,
        a.dx * b.dy - a.dy * b.dx};
}

} // namespace

Mat4x4 Mat4x4::identity() noexcept { return Mat4x4{}; }

Mat4x4 Mat4x4::translation(double tx, double ty, double tz) noexcept {
    Mat4x4 r;
    r.m[12] = tx;
    r.m[13] = ty;
    r.m[14] = tz;
    return r;
}

Mat4x4 Mat4x4::scale(double sx, double sy, double sz) noexcept {
    Mat4x4 r;
    r.m[0] = sx;
    r.m[5] = sy;
    r.m[10] = sz;
    return r;
}

Mat4x4 Mat4x4::look_at(geometry::Point3D eye,
                       geometry::Point3D target,
                       geometry::Vector3D up) noexcept {
    const geometry::Vector3D f =
        normalize_vec({target.x - eye.x, target.y - eye.y, target.z - eye.z});
    geometry::Vector3D s = normalize_vec(cross_vec(f, up));
    if (std::fabs(s.dx) + std::fabs(s.dy) + std::fabs(s.dz) <= 1e-9) {
        s = geometry::Vector3D{1.0, 0.0, 0.0};
    }
    const geometry::Vector3D u = cross_vec(s, f);

    Mat4x4 r;
    r.m[0] = s.dx;
    r.m[4] = s.dy;
    r.m[8] = s.dz;
    r.m[1] = u.dx;
    r.m[5] = u.dy;
    r.m[9] = u.dz;
    r.m[2] = -f.dx;
    r.m[6] = -f.dy;
    r.m[10] = -f.dz;
    r.m[12] = -(s.dx * eye.x + s.dy * eye.y + s.dz * eye.z);
    r.m[13] = -(u.dx * eye.x + u.dy * eye.y + u.dz * eye.z);
    r.m[14] = (f.dx * eye.x + f.dy * eye.y + f.dz * eye.z);
    return r;
}

Mat4x4 Mat4x4::perspective(double fov_rad, double aspect, double z_near, double z_far) noexcept {
    const double f = 1.0 / std::tan(std::max(0.05, fov_rad) * 0.5);
    const double safe_aspect = std::max(0.05, aspect);
    const double nf = 1.0 / (z_near - z_far);
    Mat4x4 r{};
    r.m.fill(0.0);
    r.m[0] = f / safe_aspect;
    r.m[5] = f;
    r.m[10] = (z_far + z_near) * nf;
    r.m[11] = -1.0;
    r.m[14] = (2.0 * z_far * z_near) * nf;
    return r;
}

Mat4x4 Mat4x4::orthographic(double left,
                            double right,
                            double bottom,
                            double top,
                            double z_near,
                            double z_far) noexcept {
    const double rl = std::max(1e-6, right - left);
    const double tb = std::max(1e-6, top - bottom);
    const double fn = std::max(1e-6, z_far - z_near);
    Mat4x4 r{};
    r.m.fill(0.0);
    r.m[0] = 2.0 / rl;
    r.m[5] = 2.0 / tb;
    r.m[10] = -2.0 / fn;
    r.m[12] = -(right + left) / rl;
    r.m[13] = -(top + bottom) / tb;
    r.m[14] = -(z_far + z_near) / fn;
    r.m[15] = 1.0;
    return r;
}

Mat4x4 Mat4x4::operator*(const Mat4x4& rhs) const noexcept {
    Mat4x4 out{};
    out.m.fill(0.0);
    for (std::size_t col = 0U; col < 4U; ++col) {
        for (std::size_t row = 0U; row < 4U; ++row) {
            double sum = 0.0;
            for (std::size_t k = 0U; k < 4U; ++k) {
                sum += m[k * 4U + row] * rhs.m[col * 4U + k];
            }
            out.m[col * 4U + row] = sum;
        }
    }
    return out;
}

geometry::Point3D Mat4x4::transform_point(geometry::Point3D p) const noexcept {
    const double w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
    const double inv_w = (std::fabs(w) > 1e-12) ? (1.0 / w) : 1.0;
    return geometry::Point3D{
        (m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12]) * inv_w,
        (m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13]) * inv_w,
        (m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]) * inv_w};
}

geometry::Vector3D Mat4x4::transform_direction(geometry::Vector3D v) const noexcept {
    return geometry::Vector3D{
        m[0] * v.dx + m[4] * v.dy + m[8] * v.dz,
        m[1] * v.dx + m[5] * v.dy + m[9] * v.dz,
        m[2] * v.dx + m[6] * v.dy + m[10] * v.dz};
}

bool Mat4x4::invert(Mat4x4& out) const noexcept {
    double inv[16]{};
    inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] +
             m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
    inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] -
             m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
    inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] +
             m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
    inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] -
              m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];

    inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] -
             m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
    inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] +
             m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
    inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] -
             m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
    inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] +
              m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];

    inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] +
             m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
    inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] -
             m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
    inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] +
              m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
    inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] -
              m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];

    inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] -
             m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
    inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] +
             m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
    inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] -
              m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
    inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] +
              m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];

    double det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    if (std::fabs(det) <= 1e-12) {
        return false;
    }
    det = 1.0 / det;
    for (std::size_t i = 0U; i < 16U; ++i) {
        out.m[i] = inv[i] * det;
    }
    return true;
}

bool Mat4x4::operator==(const Mat4x4& other) const noexcept {
    for (std::size_t i = 0U; i < 16U; ++i) {
        if (!approx_eq(m[i], other.m[i])) {
            return false;
        }
    }
    return true;
}

bool TwinVertex::operator==(const TwinVertex& other) const noexcept {
    return x == other.x && y == other.y && z == other.z && nx == other.nx && ny == other.ny &&
           nz == other.nz && color == other.color && node_id == other.node_id;
}

TwinMeshData::TwinMeshData(const TwinMeshData& other) {
    vertices.reserve(other.vertices.size());
    for (const auto& v : other.vertices) {
        vertices.push_back(v);
    }
    indices.reserve(other.indices.size());
    for (const auto idx : other.indices) {
        indices.push_back(idx);
    }
}

TwinMeshData& TwinMeshData::operator=(const TwinMeshData& other) {
    if (this == &other) {
        return *this;
    }
    vertices.clear();
    vertices.reserve(other.vertices.size());
    for (const auto& v : other.vertices) {
        vertices.push_back(v);
    }
    indices.clear();
    indices.reserve(other.indices.size());
    for (const auto idx : other.indices) {
        indices.push_back(idx);
    }
    return *this;
}

bool TwinMeshData::operator==(const TwinMeshData& other) const noexcept {
    return vertices == other.vertices && indices == other.indices;
}

bool TwinLineSegment::operator==(const TwinLineSegment& other) const noexcept {
    return start == other.start && end == other.end && color == other.color &&
           node_id == other.node_id && layer_mask == other.layer_mask;
}

bool TwinLabelItem::operator==(const TwinLabelItem& other) const noexcept {
    return node_id == other.node_id && floor_id == other.floor_id &&
           world_position == other.world_position && text == other.text &&
           epistemic == other.epistemic && color == other.color;
}

} // namespace firevision::digital_twin
