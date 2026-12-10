#ifndef FIREVISION_BUILDING_STATE_ZONE_MODEL_HPP
#define FIREVISION_BUILDING_STATE_ZONE_MODEL_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "firevision/building_state/floor_model.hpp"
#include "firevision/building_state/infrastructure_model.hpp"
#include "firevision/building_state/room_model.hpp"
#include "firevision/domain/entities.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/validation/validation.hpp"

namespace firevision::building_state {

inline constexpr std::size_t kMaxZoneNameBytes = 64U;
inline constexpr std::size_t kMaxZonesPerCollection = 2048U;
inline constexpr std::size_t kMaxZoneMembers = 512U;
inline constexpr std::uint32_t kZoneCollectionMagic = 0x46565A4EU; // "FVZN"
inline constexpr serialization::ContractVersion kZoneCollectionContractVersion{1U, 0U, 0U};

enum class ZoneClassification : std::uint8_t {
    Unspecified = 0U,
    General = 1U,
    FireCompartment = 2U,
    SmokeCompartment = 3U,
    RefugeArea = 4U,
    StagingArea = 5U,
    OperationalSector = 6U
};

/**
 * @brief Static organizational zone on a floor (Phase 2.1.5).
 * @note Static regions only; contains no live hazard, risk, sensor fusion, or alert state.
 *       Overlapping static zones are permitted when statically intentional.
 */
struct ZoneModel {
    domain::ids::ZoneId id{};
    domain::ids::BuildingId building_id{};
    domain::ids::FloorId floor_id{};
    std::string name{};
    ZoneClassification classification{ZoneClassification::Unspecified};
    geometry::Polygon boundary{};
    std::vector<domain::ids::RoomId> member_rooms{};
    std::vector<CorridorId> member_corridors{};

    [[nodiscard]] domain::Zone to_domain_zone() const {
        return domain::Zone{id, floor_id, name};
    }

    [[nodiscard]] bool operator==(const ZoneModel& other) const noexcept {
        return id == other.id && building_id == other.building_id &&
               floor_id == other.floor_id && name == other.name &&
               classification == other.classification &&
               boundary.vertices == other.boundary.vertices &&
               member_rooms == other.member_rooms &&
               member_corridors == other.member_corridors;
    }
};

struct ZoneCollection final : public serialization::Serializable {
    domain::ids::BuildingId building_id{};
    std::vector<ZoneModel> zones{};

    ZoneCollection() = default;
    ZoneCollection(const ZoneCollection& other);
    ZoneCollection(ZoneCollection&& other) noexcept = default;
    ZoneCollection& operator=(const ZoneCollection& other);
    ZoneCollection& operator=(ZoneCollection&& other) noexcept = default;
    ~ZoneCollection() override = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kZoneCollectionContractVersion;
    }

    [[nodiscard]] bool operator==(const ZoneCollection& other) const noexcept {
        return building_id == other.building_id && zones == other.zones;
    }
};

class ZoneCollectionValidator final : public validation::Validator<ZoneCollection> {
public:
    ZoneCollectionValidator(const FloorCollection* floors = nullptr,
                            const RoomCollection* rooms = nullptr,
                            const InfrastructureCollection* infra = nullptr) noexcept;

    void add_rule(const validation::ValidationRule<ZoneCollection>& rule) override;
    [[nodiscard]] validation::ValidationReport validate(
        const ZoneCollection& subject,
        const validation::ValidationContext& context) const override;

private:
    const FloorCollection* floors_{nullptr};
    const RoomCollection* rooms_{nullptr};
    const InfrastructureCollection* infra_{nullptr};
    std::vector<const validation::ValidationRule<ZoneCollection>*> custom_rules_;
};

class ZoneCollectionSerializer final : public serialization::BinarySerializer,
                                       public serialization::Deserializer {
public:
    [[nodiscard]] std::vector<std::uint8_t> serialize_bytes(
        const serialization::Serializable& obj) const override;

    [[nodiscard]] bool deserialize_bytes(const std::vector<std::uint8_t>& data,
                                         serialization::Serializable& out_obj) const override;
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_ZONE_MODEL_HPP
