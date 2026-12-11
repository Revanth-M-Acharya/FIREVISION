#ifndef FIREVISION_DIGITAL_TWIN_DIGITAL_TWIN_TYPES_HPP
#define FIREVISION_DIGITAL_TWIN_DIGITAL_TWIN_TYPES_HPP

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "firevision/geometry/geometry.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/spatial/spatial_acceleration.hpp"

namespace firevision::digital_twin {

inline constexpr std::uint32_t kDigitalTwinSceneMagic = 0x46564454U; // "FVDT"
inline constexpr serialization::ContractVersion kDigitalTwinSceneVersion{1U, 0U, 0U};

struct ColorRgba {
    float r{1.0f};
    float g{1.0f};
    float b{1.0f};
    float a{1.0f};

    [[nodiscard]] constexpr bool operator==(const ColorRgba& other) const noexcept {
        return r == other.r && g == other.g && b == other.b && a == other.a;
    }
};

namespace palette {
// Matte Command Palette per DOCS/13-ui-ux-specification.md
inline constexpr ColorRgba kBackground{0.043f, 0.059f, 0.078f, 1.0f};   // #0B0F14
inline constexpr ColorRgba kPanel{0.071f, 0.090f, 0.122f, 1.0f};        // #12171F
inline constexpr ColorRgba kSecondary{0.106f, 0.133f, 0.173f, 1.0f};    // #1B222C
inline constexpr ColorRgba kPrimary{0.098f, 0.463f, 0.824f, 1.0f};      // #1976D2
inline constexpr ColorRgba kDanger{0.898f, 0.224f, 0.208f, 1.0f};       // #E53935
inline constexpr ColorRgba kWarning{1.000f, 0.702f, 0.000f, 1.0f};      // #FFB300
inline constexpr ColorRgba kSuccess{0.263f, 0.627f, 0.278f, 1.0f};      // #43A047
inline constexpr ColorRgba kText{0.961f, 0.961f, 0.961f, 1.0f};         // #F5F5F5
inline constexpr ColorRgba kMuted{0.663f, 0.698f, 0.741f, 1.0f};        // #A9B2BD
inline constexpr ColorRgba kUnknownStale{0.471f, 0.565f, 0.612f, 1.0f}; // #78909C
inline constexpr ColorRgba kFloorPlate{0.150f, 0.185f, 0.235f, 0.92f};
inline constexpr ColorRgba kWallSlate{0.280f, 0.330f, 0.400f, 0.95f};
inline constexpr ColorRgba kEscapeGreen{0.263f, 0.627f, 0.278f, 0.95f};
inline constexpr ColorRgba kSelectedCyan{0.000f, 0.820f, 1.000f, 1.0f};
} // namespace palette

enum class EntityKind : std::uint8_t {
    Root = 0U,
    Building = 1U,
    Floor = 2U,
    Room = 3U,
    Corridor = 4U,
    Wall = 5U,
    Door = 6U,
    Window = 7U,
    Staircase = 8U,
    Elevator = 9U,
    Exit = 10U,
    EscapeRoute = 11U,
    Sensor = 12U,
    Occupant = 13U,
    Firefighter = 14U,
    HazardOverlay = 15U
};

[[nodiscard]] constexpr const char* to_string(EntityKind kind) noexcept {
    switch (kind) {
        case EntityKind::Root: return "Root";
        case EntityKind::Building: return "Building";
        case EntityKind::Floor: return "Floor";
        case EntityKind::Room: return "Room";
        case EntityKind::Corridor: return "Corridor";
        case EntityKind::Wall: return "Wall";
        case EntityKind::Door: return "Door";
        case EntityKind::Window: return "Window";
        case EntityKind::Staircase: return "Staircase";
        case EntityKind::Elevator: return "Elevator";
        case EntityKind::Exit: return "Exit";
        case EntityKind::EscapeRoute: return "EscapeRoute";
        case EntityKind::Sensor: return "Sensor";
        case EntityKind::Occupant: return "Occupant";
        case EntityKind::Firefighter: return "Firefighter";
        case EntityKind::HazardOverlay: return "HazardOverlay";
    }
    return "Root";
}

struct EntityRef {
    EntityKind kind{EntityKind::Root};
    std::uint64_t domain_id{0U};
    std::uint64_t sub_id{0U};

    [[nodiscard]] constexpr bool operator==(const EntityRef& other) const noexcept {
        return kind == other.kind && domain_id == other.domain_id && sub_id == other.sub_id;
    }
};

enum class TwinLayer : std::uint32_t {
    None = 0U,
    BuildingShell = (1U << 0U),
    Floors = (1U << 1U),
    Rooms = (1U << 2U),
    Walls = (1U << 3U),
    Doors = (1U << 4U),
    Windows = (1U << 5U),
    Stairs = (1U << 6U),
    Elevators = (1U << 7U),
    Exits = (1U << 8U),
    EscapeRoutes = (1U << 9U),
    Labels = (1U << 10U),
    Grid = (1U << 11U),
    FireSmoke = (1U << 12U),
    Hazards = (1U << 13U),
    Sensors = (1U << 14U),
    Occupants = (1U << 15U),
    Firefighters = (1U << 16U),
    Decisions = (1U << 17U),
    AllStructural = BuildingShell | Floors | Rooms | Walls | Doors | Windows | Stairs | Elevators |
                    Exits | EscapeRoutes | Labels,
    All = 0xFFFFFFFFU
};

[[nodiscard]] constexpr std::uint32_t layer_bit(TwinLayer l) noexcept {
    return static_cast<std::uint32_t>(l);
}

enum class TwinViewMode : std::uint8_t {
    TopView = 0U,
    Isometric3D = 1U,
    Perspective = 2U,
    Orthographic = 3U,
    SectionView = 4U,
    ExplosionView = 5U,
    FreeCamera = 6U,
    TrackingCamera = 7U
};

[[nodiscard]] constexpr const char* to_string(TwinViewMode m) noexcept {
    switch (m) {
        case TwinViewMode::TopView: return "TopView";
        case TwinViewMode::Isometric3D: return "Isometric3D";
        case TwinViewMode::Perspective: return "Perspective";
        case TwinViewMode::Orthographic: return "Orthographic";
        case TwinViewMode::SectionView: return "SectionView";
        case TwinViewMode::ExplosionView: return "ExplosionView";
        case TwinViewMode::FreeCamera: return "FreeCamera";
        case TwinViewMode::TrackingCamera: return "TrackingCamera";
    }
    return "Isometric3D";
}

enum class EpistemicVisualStatus : std::uint8_t {
    Unknown = 0U,
    Known = 1U,
    Inferred = 2U,
    Conflicting = 3U,
    Stale = 4U,
    Invalid = 5U,
    Simulated = 6U
};

[[nodiscard]] constexpr const char* to_string(EpistemicVisualStatus e) noexcept {
    switch (e) {
        case EpistemicVisualStatus::Unknown: return "UNKNOWN";
        case EpistemicVisualStatus::Known: return "KNOWN";
        case EpistemicVisualStatus::Inferred: return "INFERRED";
        case EpistemicVisualStatus::Conflicting: return "CONFLICT";
        case EpistemicVisualStatus::Stale: return "STALE";
        case EpistemicVisualStatus::Invalid: return "INVALID";
        case EpistemicVisualStatus::Simulated: return "SIMULATED";
    }
    return "UNKNOWN";
}

// Column-major 4x4 transformation matrix (OpenGL/WebGL/QNX-Screen ready).
struct Mat4x4 {
    std::array<double, 16> m{
        1.0, 0.0, 0.0, 0.0,
        0.0, 1.0, 0.0, 0.0,
        0.0, 0.0, 1.0, 0.0,
        0.0, 0.0, 0.0, 1.0};

    [[nodiscard]] static Mat4x4 identity() noexcept;
    [[nodiscard]] static Mat4x4 translation(double tx, double ty, double tz) noexcept;
    [[nodiscard]] static Mat4x4 scale(double sx, double sy, double sz) noexcept;
    [[nodiscard]] static Mat4x4 look_at(geometry::Point3D eye,
                                        geometry::Point3D target,
                                        geometry::Vector3D up) noexcept;
    [[nodiscard]] static Mat4x4 perspective(double fov_rad,
                                            double aspect,
                                            double z_near,
                                            double z_far) noexcept;
    [[nodiscard]] static Mat4x4 orthographic(double left,
                                             double right,
                                             double bottom,
                                             double top,
                                             double z_near,
                                             double z_far) noexcept;

    [[nodiscard]] Mat4x4 operator*(const Mat4x4& rhs) const noexcept;
    [[nodiscard]] geometry::Point3D transform_point(geometry::Point3D p) const noexcept;
    [[nodiscard]] geometry::Vector3D transform_direction(geometry::Vector3D v) const noexcept;
    [[nodiscard]] bool invert(Mat4x4& out) const noexcept;
    [[nodiscard]] bool operator==(const Mat4x4& other) const noexcept;
};

struct Ray3D {
    geometry::Point3D origin{};
    geometry::Vector3D direction{0.0, 0.0, -1.0};
};

struct RayHit {
    bool hit{false};
    std::uint64_t node_id{0U};
    EntityRef entity{};
    double distance{0.0};
    geometry::Point3D point{};
    std::string label{};
};

struct TwinVertex {
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};
    float nx{0.0f};
    float ny{0.0f};
    float nz{1.0f};
    ColorRgba color{};
    std::uint64_t node_id{0U};

    [[nodiscard]] bool operator==(const TwinVertex& other) const noexcept;
};

struct TwinMeshData {
    std::vector<TwinVertex> vertices{};
    std::vector<std::uint32_t> indices{};

    TwinMeshData() = default;
    TwinMeshData(const TwinMeshData& other);
    TwinMeshData(TwinMeshData&& other) noexcept = default;
    TwinMeshData& operator=(const TwinMeshData& other);
    TwinMeshData& operator=(TwinMeshData&& other) noexcept = default;
    ~TwinMeshData() = default;

    [[nodiscard]] bool empty() const noexcept { return vertices.empty() || indices.empty(); }
    [[nodiscard]] bool operator==(const TwinMeshData& other) const noexcept;
};

struct TwinLineSegment {
    geometry::Point3D start{};
    geometry::Point3D end{};
    ColorRgba color{};
    std::uint64_t node_id{0U};
    std::uint32_t layer_mask{layer_bit(TwinLayer::Floors)};

    [[nodiscard]] bool operator==(const TwinLineSegment& other) const noexcept;
};

struct TwinLabelItem {
    std::uint64_t node_id{0U};
    std::uint64_t floor_id{0U};
    geometry::Point3D world_position{};
    std::string text{};
    EpistemicVisualStatus epistemic{EpistemicVisualStatus::Known};
    ColorRgba color{palette::kText};

    [[nodiscard]] bool operator==(const TwinLabelItem& other) const noexcept;
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_DIGITAL_TWIN_TYPES_HPP
