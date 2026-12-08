#ifndef FIREVISION_GEOMETRY_GEOMETRY_HPP
#define FIREVISION_GEOMETRY_GEOMETRY_HPP

#include <array>
#include <cstdint>
#include <vector>

#include "firevision/units/units.hpp"

namespace firevision::geometry {

/**
 * @brief Immutable 2D point in meters.
 */
struct Point2D {
    double x{0.0};
    double y{0.0};

    [[nodiscard]] constexpr bool operator==(const Point2D& other) const noexcept {
        return x == other.x && y == other.y;
    }
};

/**
 * @brief Immutable 3D point in meters.
 */
struct Point3D {
    double x{0.0};
    double y{0.0};
    double z{0.0};

    [[nodiscard]] constexpr bool operator==(const Point3D& other) const noexcept {
        return x == other.x && y == other.y && z == other.z;
    }
};

/**
 * @brief Immutable 2D Euclidean vector.
 */
struct Vector2D {
    double dx{0.0};
    double dy{0.0};

    [[nodiscard]] constexpr Vector2D operator+(const Vector2D& other) const noexcept {
        return Vector2D{dx + other.dx, dy + other.dy};
    }
    [[nodiscard]] constexpr Vector2D operator-(const Vector2D& other) const noexcept {
        return Vector2D{dx - other.dx, dy - other.dy};
    }
    [[nodiscard]] constexpr double dot(const Vector2D& other) const noexcept {
        return (dx * other.dx) + (dy * other.dy);
    }
};

/**
 * @brief Immutable 3D Euclidean vector.
 */
struct Vector3D {
    double dx{0.0};
    double dy{0.0};
    double dz{0.0};

    [[nodiscard]] constexpr Vector3D operator+(const Vector3D& other) const noexcept {
        return Vector3D{dx + other.dx, dy + other.dy, dz + other.dz};
    }
    [[nodiscard]] constexpr Vector3D operator-(const Vector3D& other) const noexcept {
        return Vector3D{dx - other.dx, dy - other.dy, dz - other.dz};
    }
    [[nodiscard]] constexpr double dot(const Vector3D& other) const noexcept {
        return (dx * other.dx) + (dy * other.dy) + (dz * other.dz);
    }
};

/**
 * @brief Immutable 2D dimensions.
 */
struct Size2D {
    units::Distance width{};
    units::Distance height{};
};

/**
 * @brief Immutable 3D dimensions.
 */
struct Size3D {
    units::Distance width{};
    units::Distance depth{};
    units::Distance height{};
};

/**
 * @brief Immutable axis-aligned 2D rectangle.
 */
struct Rectangle {
    Point2D origin{};
    Size2D size{};
};

/**
 * @brief Immutable axis-aligned 3D bounding box.
 */
struct BoundingBox {
    Point3D min_corner{};
    Point3D max_corner{};

    [[nodiscard]] constexpr bool contains(const Point3D& pt) const noexcept {
        return pt.x >= min_corner.x && pt.x <= max_corner.x &&
               pt.y >= min_corner.y && pt.y <= max_corner.y &&
               pt.z >= min_corner.z && pt.z <= max_corner.z;
    }
};

/**
 * @brief Immutable 3D line segment between two endpoints.
 */
struct LineSegment {
    Point3D start{};
    Point3D end{};
};

/**
 * @brief Immutable 2D polygon represented by ordered vertices.
 */
struct Polygon {
    std::vector<Point2D> vertices{};
};

/**
 * @brief Immutable 2D circle.
 */
struct Circle {
    Point2D center{};
    units::Distance radius{};
};

/**
 * @brief Immutable planar angle in radians.
 */
struct Angle {
    double radians{0.0};

    [[nodiscard]] static constexpr Angle from_radians(double rad) noexcept {
        return Angle{rad};
    }
};

/**
 * @brief Immutable normalized-intent 3D direction vector.
 */
struct Direction {
    Vector3D unit_vector{1.0, 0.0, 0.0};
};

/**
 * @brief Immutable 2D affine transform (3x3 row-major matrix).
 */
struct Transform2D {
    std::array<double, 9U> matrix{1.0, 0.0, 0.0,
                                  0.0, 1.0, 0.0,
                                  0.0, 0.0, 1.0};
};

/**
 * @brief Immutable 3D affine transform (4x4 row-major matrix).
 */
struct Transform3D {
    std::array<double, 16U> matrix{1.0, 0.0, 0.0, 0.0,
                                   0.0, 1.0, 0.0, 0.0,
                                   0.0, 0.0, 1.0, 0.0,
                                   0.0, 0.0, 0.0, 1.0};
};

/**
 * @brief Coordinate reference frame tag.
 */
enum class CoordinateFrame : std::uint8_t {
    World = 0U,
    Building = 1U,
    Floor = 2U,
    Room = 3U,
    Grid = 4U
};

/**
 * @brief Discrete 3D grid cell coordinate.
 */
struct GridCoordinate {
    std::int32_t ix{0};
    std::int32_t iy{0};
    std::int32_t iz{0};
};

/**
 * @brief Strongly typed coordinate in the World frame.
 */
struct WorldCoordinate {
    Point3D point{};
    static constexpr CoordinateFrame kFrame = CoordinateFrame::World;
};

/**
 * @brief Strongly typed coordinate in the Building frame.
 */
struct BuildingCoordinate {
    Point3D point{};
    static constexpr CoordinateFrame kFrame = CoordinateFrame::Building;
};

/**
 * @brief Strongly typed coordinate in a Floor frame.
 */
struct FloorCoordinate {
    std::int32_t floor_index{0};
    Point2D point{};
    static constexpr CoordinateFrame kFrame = CoordinateFrame::Floor;
};

/**
 * @brief Strongly typed coordinate in a Room frame.
 */
struct RoomCoordinate {
    std::uint64_t room_id{0U};
    Point2D point{};
    static constexpr CoordinateFrame kFrame = CoordinateFrame::Room;
};

} // namespace firevision::geometry

#endif // FIREVISION_GEOMETRY_GEOMETRY_HPP
