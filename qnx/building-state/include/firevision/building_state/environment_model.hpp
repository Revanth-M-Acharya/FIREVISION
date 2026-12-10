#ifndef FIREVISION_BUILDING_STATE_ENVIRONMENT_MODEL_HPP
#define FIREVISION_BUILDING_STATE_ENVIRONMENT_MODEL_HPP

#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/building_state/dynamic_building_state.hpp"
#include "firevision/building_state/static_building_digital_model.hpp"
#include "firevision/core/status.hpp"
#include "firevision/domain/entities.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/time/time.hpp"
#include "firevision/units/units.hpp"
#include "firevision/validation/validation.hpp"

namespace firevision::building_state {

inline constexpr std::size_t kMaxEnvironmentZones = 2048U;
inline constexpr std::size_t kMaxHazardRegions = 4096U;
inline constexpr std::size_t kMaxEnvStringBytes = 64U;
inline constexpr std::uint32_t kEnvironmentModelMagic = 0x4656454EU; // "FVEN"
inline constexpr serialization::ContractVersion kEnvironmentModelContractVersion{1U, 0U, 0U};

/**
 * @brief Distinguishes measured, modeled, simulated, and manual environmental data.
 */
enum class EnvironmentSourceKind : std::uint8_t {
    Unspecified = 0U,
    Measured = 1U,
    Modeled = 2U,
    Simulated = 3U,
    ManualReport = 4U
};

enum class HazardCategory : std::uint8_t {
    Unspecified = 0U,
    Fire = 1U,
    Smoke = 2U,
    Heat = 3U,
    ToxicGas = 4U,
    LowVisibility = 5U,
    Structural = 6U,
    Other = 7U
};

/**
 * @brief Spatial hazard observation/region anchored to a floor and optional static zone.
 * @note Carries provenance, uncertainty, and timestamps; establishes no safety thresholds.
 */
struct HazardRegion {
    domain::ids::HazardId id{};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    HazardCategory category{HazardCategory::Unspecified};
    EnvironmentSourceKind source_kind{EnvironmentSourceKind::Unspecified};
    geometry::Polygon footprint{};
    double intensity{0.0}; // Normalized observation magnitude [0.0, 1.0], not a risk decision
    DynamicObservationMeta meta{};

    HazardRegion() = default;
    HazardRegion(const HazardRegion& other);
    HazardRegion(HazardRegion&& other) noexcept = default;
    HazardRegion& operator=(const HazardRegion& other);
    HazardRegion& operator=(HazardRegion&& other) noexcept = default;
    ~HazardRegion() = default;

    [[nodiscard]] domain::Hazard to_domain_hazard() const;

    [[nodiscard]] bool operator==(const HazardRegion& other) const noexcept {
        return id == other.id && floor_id == other.floor_id && zone_id == other.zone_id &&
               category == other.category && source_kind == other.source_kind &&
               footprint.vertices == other.footprint.vertices &&
               intensity == other.intensity && meta == other.meta;
    }
};

/**
 * @brief Time-varying environmental conditions associated with a static Zone.
 */
struct EnvironmentalZoneCondition {
    domain::ids::ZoneId zone_id{};
    domain::ids::FloorId floor_id{};
    EnvironmentSourceKind source_kind{EnvironmentSourceKind::Unspecified};
    units::Temperature temperature{};
    units::SmokeDensity smoke_density{};
    units::GasConcentration gas_concentration{};
    units::Visibility visibility{};
    units::Humidity humidity{};
    units::Pressure pressure{};
    std::string gas_species{};
    DynamicObservationMeta meta{};

    [[nodiscard]] bool operator==(const EnvironmentalZoneCondition& other) const noexcept {
        return zone_id == other.zone_id && floor_id == other.floor_id &&
               source_kind == other.source_kind && temperature == other.temperature &&
               smoke_density == other.smoke_density &&
               gas_concentration == other.gas_concentration &&
               visibility == other.visibility && humidity == other.humidity &&
               pressure == other.pressure && gas_species == other.gas_species &&
               meta == other.meta;
    }
};

/**
 * @brief Immutable snapshot of environmental conditions and hazard observations (Phase 2.4).
 */
struct EnvironmentSnapshot final : public serialization::Serializable {
    domain::ids::BuildingId building_id{};
    std::uint64_t version{0U};
    time::Timestamp captured_at{};
    std::vector<EnvironmentalZoneCondition> zone_conditions{};
    std::vector<HazardRegion> hazard_regions{};

    EnvironmentSnapshot() = default;
    EnvironmentSnapshot(const EnvironmentSnapshot& other);
    EnvironmentSnapshot(EnvironmentSnapshot&& other) noexcept = default;
    EnvironmentSnapshot& operator=(const EnvironmentSnapshot& other);
    EnvironmentSnapshot& operator=(EnvironmentSnapshot&& other) noexcept = default;
    ~EnvironmentSnapshot() override = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kEnvironmentModelContractVersion;
    }

    [[nodiscard]] bool operator==(const EnvironmentSnapshot& other) const noexcept {
        return building_id == other.building_id && version == other.version &&
               captured_at == other.captured_at &&
               zone_conditions == other.zone_conditions &&
               hazard_regions == other.hazard_regions;
    }
};

/**
 * @brief Thread-safe, bounded tracker for environmental observations (no simulation/risk logic).
 */
class EnvironmentModelTracker {
public:
    EnvironmentModelTracker(const StaticBuildingDigitalModel& static_model,
                            time::Duration freshness_limit);

    [[nodiscard]] core::Status update_zone_condition(EnvironmentalZoneCondition condition);
    [[nodiscard]] core::Status update_hazard_region(HazardRegion region);
    [[nodiscard]] core::Status restore_snapshot(const EnvironmentSnapshot& snapshot);

    [[nodiscard]] EnvironmentSnapshot snapshot(const time::Timestamp& now) const;
    [[nodiscard]] std::optional<EnvironmentalZoneCondition> find_zone_condition(
        domain::ids::ZoneId id) const;
    [[nodiscard]] std::optional<HazardRegion> find_hazard(domain::ids::HazardId id) const;
    [[nodiscard]] std::uint64_t current_version() const noexcept;

private:
    const StaticBuildingDigitalModel& static_model_;
    time::Duration freshness_limit_;
    mutable std::mutex mutex_;
    std::uint64_t version_{0U};
    std::map<domain::ids::ZoneId, EnvironmentalZoneCondition> zone_conditions_;
    std::map<domain::ids::HazardId, HazardRegion> hazard_regions_;
};

class EnvironmentValidator final : public validation::Validator<EnvironmentSnapshot> {
public:
    explicit EnvironmentValidator(
        const StaticBuildingDigitalModel* static_model = nullptr) noexcept;

    void add_rule(const validation::ValidationRule<EnvironmentSnapshot>& rule) override;
    [[nodiscard]] validation::ValidationReport validate(
        const EnvironmentSnapshot& subject,
        const validation::ValidationContext& context) const override;

private:
    const StaticBuildingDigitalModel* static_model_{nullptr};
    std::vector<const validation::ValidationRule<EnvironmentSnapshot>*> custom_rules_;
};

class EnvironmentSerializer final : public serialization::BinarySerializer,
                                    public serialization::Deserializer {
public:
    [[nodiscard]] std::vector<std::uint8_t> serialize_bytes(
        const serialization::Serializable& obj) const override;

    [[nodiscard]] bool deserialize_bytes(const std::vector<std::uint8_t>& data,
                                         serialization::Serializable& out_obj) const override;
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_ENVIRONMENT_MODEL_HPP
