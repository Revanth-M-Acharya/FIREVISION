#ifndef FIREVISION_BUILDING_STATE_INFRASTRUCTURE_MODEL_HPP
#define FIREVISION_BUILDING_STATE_INFRASTRUCTURE_MODEL_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "firevision/building_state/floor_model.hpp"
#include "firevision/building_state/room_model.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/domain/ids/typed_id.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/units/units.hpp"
#include "firevision/validation/validation.hpp"

namespace firevision::building_state {

inline constexpr std::size_t kMaxInfraLabelBytes = 64U;
inline constexpr std::size_t kMaxInfraItemsPerFamily = 16384U;
inline constexpr std::size_t kMaxConnectedRefs = 256U;
inline constexpr std::uint32_t kInfrastructureMagic = 0x4656494EU; // "FVIN"
inline constexpr serialization::ContractVersion kInfrastructureContractVersion{1U, 0U, 0U};

struct CorridorTag {
    static constexpr const char* kPrefix = "COR";
};
struct DoorTag {
    static constexpr const char* kPrefix = "DOR";
};
struct WindowTag {
    static constexpr const char* kPrefix = "WIN";
};

using CorridorId = domain::ids::TypedId<CorridorTag>;
using DoorId = domain::ids::TypedId<DoorTag>;
using WindowId = domain::ids::TypedId<WindowTag>;

enum class SpaceKind : std::uint8_t {
    Unspecified = 0U,
    Room = 1U,
    Corridor = 2U,
    Staircase = 3U,
    Elevator = 4U,
    Exit = 5U,
    Exterior = 6U
};

/**
 * @brief Strongly tagged reference to a modeled space or exterior boundary.
 */
struct SpaceRef {
    SpaceKind kind{SpaceKind::Unspecified};
    std::uint64_t id{0U};

    [[nodiscard]] constexpr bool operator==(const SpaceRef& other) const noexcept {
        return kind == other.kind && id == other.id;
    }
    [[nodiscard]] constexpr bool operator!=(const SpaceRef& other) const noexcept {
        return !(*this == other);
    }
};

/**
 * @brief Static corridor circulation segment on a floor (no live hazard/availability state).
 */
struct CorridorModel {
    CorridorId id{};
    domain::ids::FloorId floor_id{};
    std::string label{};
    geometry::LineSegment centerline{};
    units::Distance width{};
    std::vector<domain::ids::RoomId> connected_rooms{};

    [[nodiscard]] bool operator==(const CorridorModel& other) const noexcept {
        return id == other.id && floor_id == other.floor_id && label == other.label &&
               centerline.start == other.centerline.start &&
               centerline.end == other.centerline.end && width == other.width &&
               connected_rooms == other.connected_rooms;
    }
};

/**
 * @brief Static doorway portal connecting two spaces on a floor (no open/closed dynamic state).
 */
struct DoorModel {
    DoorId id{};
    domain::ids::FloorId floor_id{};
    std::string label{};
    geometry::Point2D position{};
    units::Distance width{};
    SpaceRef space_a{};
    SpaceRef space_b{};
    bool fire_rated{false};

    [[nodiscard]] bool operator==(const DoorModel& other) const noexcept {
        return id == other.id && floor_id == other.floor_id && label == other.label &&
               position == other.position && width == other.width &&
               space_a == other.space_a && space_b == other.space_b &&
               fire_rated == other.fire_rated;
    }
};

/**
 * @brief Static exterior/interior window opening associated with a room and floor.
 */
struct WindowModel {
    WindowId id{};
    domain::ids::FloorId floor_id{};
    domain::ids::RoomId room_id{};
    geometry::Point2D position{};
    units::Distance width{};
    units::Distance sill_height{};
    bool egress_capable{false};

    [[nodiscard]] bool operator==(const WindowModel& other) const noexcept {
        return id == other.id && floor_id == other.floor_id && room_id == other.room_id &&
               position == other.position && width == other.width &&
               sill_height == other.sill_height && egress_capable == other.egress_capable;
    }
};

/**
 * @brief Static vertical staircase connector serving >= 2 floors (no passability dynamic state).
 */
struct StaircaseModel {
    domain::ids::StairId id{};
    domain::ids::BuildingId building_id{};
    std::string label{};
    geometry::Point2D position{};
    units::Distance width{};
    std::vector<domain::ids::FloorId> connected_floors{};
    bool enclosed{false};

    [[nodiscard]] bool operator==(const StaircaseModel& other) const noexcept {
        return id == other.id && building_id == other.building_id && label == other.label &&
               position == other.position && width == other.width &&
               connected_floors == other.connected_floors && enclosed == other.enclosed;
    }
};

/**
 * @brief Static vertical elevator shaft serving >= 2 floors (no operational dynamic state).
 */
struct ElevatorModel {
    domain::ids::ElevatorId id{};
    domain::ids::BuildingId building_id{};
    std::string label{};
    geometry::Point2D position{};
    geometry::Size2D cab_size{};
    std::vector<domain::ids::FloorId> served_floors{};
    bool firefighter_service_capable{false};

    [[nodiscard]] bool operator==(const ElevatorModel& other) const noexcept {
        return id == other.id && building_id == other.building_id && label == other.label &&
               position == other.position && cab_size.width == other.cab_size.width &&
               cab_size.height == other.cab_size.height && served_floors == other.served_floors &&
               firefighter_service_capable == other.firefighter_service_capable;
    }
};

/**
 * @brief Static building egress exit (no live availability/blocked state).
 */
struct ExitModel {
    domain::ids::ExitId id{};
    domain::ids::FloorId floor_id{};
    std::string label{};
    geometry::Point2D position{};
    units::Distance width{};
    SpaceRef connected_space{};
    bool leads_exterior{true};

    [[nodiscard]] bool operator==(const ExitModel& other) const noexcept {
        return id == other.id && floor_id == other.floor_id && label == other.label &&
               position == other.position && width == other.width &&
               connected_space == other.connected_space && leads_exterior == other.leads_exterior;
    }
};

/**
 * @brief Static building circulation and access infrastructure collection (Phase 2.1.4).
 */
struct InfrastructureCollection final : public serialization::Serializable {
    domain::ids::BuildingId building_id{};
    std::vector<CorridorModel> corridors{};
    std::vector<DoorModel> doors{};
    std::vector<WindowModel> windows{};
    std::vector<StaircaseModel> staircases{};
    std::vector<ElevatorModel> elevators{};
    std::vector<ExitModel> exits{};

    InfrastructureCollection() = default;
    InfrastructureCollection(const InfrastructureCollection& other);
    InfrastructureCollection(InfrastructureCollection&& other) noexcept = default;
    InfrastructureCollection& operator=(const InfrastructureCollection& other);
    InfrastructureCollection& operator=(InfrastructureCollection&& other) noexcept = default;
    ~InfrastructureCollection() override = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kInfrastructureContractVersion;
    }

    [[nodiscard]] bool operator==(const InfrastructureCollection& other) const noexcept {
        return building_id == other.building_id && corridors == other.corridors &&
               doors == other.doors && windows == other.windows &&
               staircases == other.staircases && elevators == other.elevators &&
               exits == other.exits;
    }
};

class InfrastructureValidator final : public validation::Validator<InfrastructureCollection> {
public:
    InfrastructureValidator(const FloorCollection* floors = nullptr,
                            const RoomCollection* rooms = nullptr) noexcept;

    void add_rule(const validation::ValidationRule<InfrastructureCollection>& rule) override;
    [[nodiscard]] validation::ValidationReport validate(
        const InfrastructureCollection& subject,
        const validation::ValidationContext& context) const override;

private:
    const FloorCollection* floors_{nullptr};
    const RoomCollection* rooms_{nullptr};
    std::vector<const validation::ValidationRule<InfrastructureCollection>*> custom_rules_;
};

class InfrastructureSerializer final : public serialization::BinarySerializer,
                                       public serialization::Deserializer {
public:
    [[nodiscard]] std::vector<std::uint8_t> serialize_bytes(
        const serialization::Serializable& obj) const override;

    [[nodiscard]] bool deserialize_bytes(const std::vector<std::uint8_t>& data,
                                         serialization::Serializable& out_obj) const override;
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_INFRASTRUCTURE_MODEL_HPP
