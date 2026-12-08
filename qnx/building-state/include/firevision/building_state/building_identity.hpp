#ifndef FIREVISION_BUILDING_STATE_BUILDING_IDENTITY_HPP
#define FIREVISION_BUILDING_STATE_BUILDING_IDENTITY_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "firevision/domain/entities.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/time/time.hpp"
#include "firevision/units/units.hpp"
#include "firevision/validation/validation.hpp"

namespace firevision::building_state {

inline constexpr std::size_t kMaxBuildingNameBytes = 128U;
inline constexpr std::size_t kMaxMetadataFieldBytes = 128U;
inline constexpr std::uint32_t kBuildingIdentityMagic = 0x46564249U; // "FVBI"
inline constexpr serialization::ContractVersion kBuildingIdentityContractVersion{1U, 0U, 0U};

enum class BuildingClassification : std::uint8_t {
    Unspecified = 0U,
    Residential = 1U,
    Commercial = 2U,
    Industrial = 3U,
    Institutional = 4U,
    MixedUse = 5U,
    CriticalInfrastructure = 6U
};

enum class ProvenanceKind : std::uint8_t {
    Unspecified = 0U,
    VerifiedFacilityMap = 1U,
    ManualEntry = 2U,
    SyntheticDemo = 3U
};

struct ValueProvenance {
    std::string source_id{};
    ProvenanceKind kind{ProvenanceKind::Unspecified};
    time::Timestamp recorded_at{};
    std::uint64_t map_revision{0U};

    [[nodiscard]] bool operator==(const ValueProvenance& other) const noexcept {
        return source_id == other.source_id && kind == other.kind &&
               recorded_at == other.recorded_at && map_revision == other.map_revision;
    }
};

struct SiteMetadata {
    std::string site_id{};
    std::string street_address{};
    std::string city{};
    std::string postal_code{};

    [[nodiscard]] bool operator==(const SiteMetadata& other) const noexcept {
        return site_id == other.site_id && street_address == other.street_address &&
               city == other.city && postal_code == other.postal_code;
    }
};

struct ReferenceFrameMetadata {
    geometry::CoordinateFrame frame{geometry::CoordinateFrame::Building};
    geometry::WorldCoordinate world_origin{};
    units::Distance elevation_offset{};

    [[nodiscard]] bool operator==(const ReferenceFrameMetadata& other) const noexcept {
        return frame == other.frame && world_origin.point == other.world_origin.point &&
               elevation_offset == other.elevation_offset;
    }
};

/**
 * @brief Canonical static Building Identity & metadata record (Phase 2.1.1).
 * @note Contains no floors, rooms, infrastructure, zones, graph, or dynamic state.
 */
struct BuildingIdentity final : public serialization::Serializable {
    domain::ids::BuildingId id{};
    std::string name{};
    BuildingClassification classification{BuildingClassification::Unspecified};
    SiteMetadata site{};
    ReferenceFrameMetadata reference_frame{};
    std::uint32_t declared_floor_count{0U};
    ValueProvenance provenance{};

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kBuildingIdentityContractVersion;
    }

    [[nodiscard]] bool same_identity(const BuildingIdentity& other) const noexcept {
        return id.is_valid() && id == other.id;
    }

    [[nodiscard]] bool operator==(const BuildingIdentity& other) const noexcept {
        return id == other.id && name == other.name && classification == other.classification &&
               site == other.site && reference_frame == other.reference_frame &&
               declared_floor_count == other.declared_floor_count && provenance == other.provenance;
    }

    [[nodiscard]] bool operator!=(const BuildingIdentity& other) const noexcept {
        return !(*this == other);
    }

    [[nodiscard]] domain::Building to_domain_building() const {
        return domain::Building{id, name, declared_floor_count};
    }
};

/**
 * @brief Validates BuildingIdentity invariants using shared/validation.
 */
class BuildingIdentityValidator final : public validation::Validator<BuildingIdentity> {
public:
    BuildingIdentityValidator();

    void add_rule(const validation::ValidationRule<BuildingIdentity>& rule) override;
    [[nodiscard]] validation::ValidationReport validate(
        const BuildingIdentity& subject,
        const validation::ValidationContext& context) const override;

private:
    std::vector<const validation::ValidationRule<BuildingIdentity>*> custom_rules_;
};

/**
 * @brief Deterministic versioned binary serializer/deserializer for BuildingIdentity.
 */
class BuildingIdentitySerializer final : public serialization::BinarySerializer,
                                         public serialization::Deserializer {
public:
    [[nodiscard]] std::vector<std::uint8_t> serialize_bytes(
        const serialization::Serializable& obj) const override;

    [[nodiscard]] bool deserialize_bytes(const std::vector<std::uint8_t>& data,
                                         serialization::Serializable& out_obj) const override;
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_BUILDING_IDENTITY_HPP
