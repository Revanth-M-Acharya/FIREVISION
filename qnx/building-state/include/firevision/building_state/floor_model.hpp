#ifndef FIREVISION_BUILDING_STATE_FLOOR_MODEL_HPP
#define FIREVISION_BUILDING_STATE_FLOOR_MODEL_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "firevision/domain/entities.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/units/units.hpp"
#include "firevision/validation/validation.hpp"

namespace firevision::building_state {

inline constexpr std::size_t kMaxFloorLabelBytes = 32U;
inline constexpr std::size_t kMaxFloorsPerBuilding = 256U;
inline constexpr std::uint32_t kFloorCollectionMagic = 0x4656464CU; // "FVFL"
inline constexpr serialization::ContractVersion kFloorCollectionContractVersion{1U, 0U, 0U};

enum class FloorKind : std::uint8_t {
    Unspecified = 0U,
    Basement = 1U,
    Ground = 2U,
    Mezzanine = 3U,
    Standard = 4U,
    Roof = 5U
};

/**
 * @brief Static floor representation belonging to a building (Phase 2.1.2).
 * @note Supports non-numeric labels (e.g. "B1", "G", "M") with explicit deterministic order_index.
 */
struct FloorModel {
    domain::ids::FloorId id{};
    domain::ids::BuildingId building_id{};
    std::int32_t order_index{0};
    std::string label{};
    FloorKind kind{FloorKind::Unspecified};
    units::Distance elevation{};
    units::Distance height{};
    geometry::Rectangle footprint{};

    [[nodiscard]] geometry::FloorCoordinate local_origin() const noexcept {
        return geometry::FloorCoordinate{order_index, footprint.origin};
    }

    [[nodiscard]] domain::Floor to_domain_floor() const noexcept {
        return domain::Floor{id, building_id, order_index, elevation.value()};
    }

    [[nodiscard]] bool operator==(const FloorModel& other) const noexcept {
        return id == other.id && building_id == other.building_id &&
               order_index == other.order_index && label == other.label &&
               kind == other.kind && elevation == other.elevation && height == other.height &&
               footprint.origin == other.footprint.origin &&
               footprint.size.width == other.footprint.size.width &&
               footprint.size.height == other.footprint.size.height;
    }
};

/**
 * @brief Ordered collection of static floors for one building.
 */
struct FloorCollection final : public serialization::Serializable {
    domain::ids::BuildingId building_id{};
    std::vector<FloorModel> floors{};

    FloorCollection() = default;
    FloorCollection(const FloorCollection& other);
    FloorCollection(FloorCollection&& other) noexcept = default;
    FloorCollection& operator=(const FloorCollection& other);
    FloorCollection& operator=(FloorCollection&& other) noexcept = default;
    ~FloorCollection() override = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kFloorCollectionContractVersion;
    }

    void sort_deterministic();

    [[nodiscard]] bool operator==(const FloorCollection& other) const noexcept {
        return building_id == other.building_id && floors == other.floors;
    }
};

class FloorCollectionValidator final : public validation::Validator<FloorCollection> {
public:
    void add_rule(const validation::ValidationRule<FloorCollection>& rule) override;
    [[nodiscard]] validation::ValidationReport validate(
        const FloorCollection& subject,
        const validation::ValidationContext& context) const override;

private:
    std::vector<const validation::ValidationRule<FloorCollection>*> custom_rules_;
};

class FloorCollectionSerializer final : public serialization::BinarySerializer,
                                        public serialization::Deserializer {
public:
    [[nodiscard]] std::vector<std::uint8_t> serialize_bytes(
        const serialization::Serializable& obj) const override;

    [[nodiscard]] bool deserialize_bytes(const std::vector<std::uint8_t>& data,
                                         serialization::Serializable& out_obj) const override;
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_FLOOR_MODEL_HPP
