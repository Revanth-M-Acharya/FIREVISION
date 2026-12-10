#ifndef FIREVISION_BUILDING_STATE_ROOM_MODEL_HPP
#define FIREVISION_BUILDING_STATE_ROOM_MODEL_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "firevision/building_state/floor_model.hpp"
#include "firevision/domain/entities.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/units/units.hpp"
#include "firevision/validation/validation.hpp"

namespace firevision::building_state {

inline constexpr std::size_t kMaxRoomLabelBytes = 64U;
inline constexpr std::size_t kMaxPolygonVertices = 128U;
inline constexpr std::size_t kMaxRoomsPerCollection = 16384U;
inline constexpr std::uint32_t kRoomCollectionMagic = 0x4656524DU; // "FVRM"
inline constexpr serialization::ContractVersion kRoomCollectionContractVersion{1U, 0U, 0U};

enum class RoomType : std::uint8_t {
    Unspecified = 0U,
    Office = 1U,
    Lobby = 2U,
    Utility = 3U,
    Mechanical = 4U,
    StairLanding = 5U,
    Refuge = 6U,
    Storage = 7U,
    Medical = 8U,
    Other = 9U
};

/**
 * @brief Static room representation contained within a single floor (Phase 2.1.3).
 * @note Boundary polygon coordinates are expressed in the parent floor's 2D coordinate frame.
 *       Contains no dynamic occupancy, sensor, or hazard state.
 */
struct RoomModel {
    domain::ids::RoomId id{};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{}; // Optional in Phase 2.1.3 (0 if unassigned before 2.1.5)
    std::string label{};
    RoomType type{RoomType::Unspecified};
    geometry::Polygon boundary{};
    units::Distance ceiling_height{}; // 0 = unspecified; >0 = explicit static ceiling height

    [[nodiscard]] units::Area compute_area() const noexcept;

    [[nodiscard]] geometry::RoomCoordinate local_origin() const noexcept {
        const geometry::Point2D pt = boundary.vertices.empty()
                                         ? geometry::Point2D{}
                                         : boundary.vertices.front();
        return geometry::RoomCoordinate{id.value(), pt};
    }

    [[nodiscard]] domain::Room to_domain_room() const {
        return domain::Room{id, floor_id, zone_id, label, compute_area().value()};
    }

    [[nodiscard]] bool operator==(const RoomModel& other) const noexcept {
        return id == other.id && floor_id == other.floor_id && zone_id == other.zone_id &&
               label == other.label && type == other.type &&
               boundary.vertices == other.boundary.vertices &&
               ceiling_height == other.ceiling_height;
    }
};

/**
 * @brief Deterministic collection of static rooms within a building.
 */
struct RoomCollection final : public serialization::Serializable {
    domain::ids::BuildingId building_id{};
    std::vector<RoomModel> rooms{};

    RoomCollection() = default;
    RoomCollection(const RoomCollection& other);
    RoomCollection(RoomCollection&& other) noexcept = default;
    RoomCollection& operator=(const RoomCollection& other);
    RoomCollection& operator=(RoomCollection&& other) noexcept = default;
    ~RoomCollection() override = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kRoomCollectionContractVersion;
    }

    [[nodiscard]] std::vector<RoomModel> rooms_on_floor(domain::ids::FloorId floor_id) const;

    [[nodiscard]] bool operator==(const RoomCollection& other) const noexcept {
        return building_id == other.building_id && rooms == other.rooms;
    }
};

class RoomCollectionValidator final : public validation::Validator<RoomCollection> {
public:
    explicit RoomCollectionValidator(const FloorCollection* floors = nullptr) noexcept;

    void add_rule(const validation::ValidationRule<RoomCollection>& rule) override;
    [[nodiscard]] validation::ValidationReport validate(
        const RoomCollection& subject,
        const validation::ValidationContext& context) const override;

private:
    const FloorCollection* floors_{nullptr};
    std::vector<const validation::ValidationRule<RoomCollection>*> custom_rules_;
};

class RoomCollectionSerializer final : public serialization::BinarySerializer,
                                       public serialization::Deserializer {
public:
    [[nodiscard]] std::vector<std::uint8_t> serialize_bytes(
        const serialization::Serializable& obj) const override;

    [[nodiscard]] bool deserialize_bytes(const std::vector<std::uint8_t>& data,
                                         serialization::Serializable& out_obj) const override;
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_ROOM_MODEL_HPP
