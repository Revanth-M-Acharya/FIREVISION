#ifndef FIREVISION_BUILDING_STATE_DELTA_ENGINE_HPP
#define FIREVISION_BUILDING_STATE_DELTA_ENGINE_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "firevision/building_state/dynamic_building_state.hpp"
#include "firevision/building_state/environment_model.hpp"
#include "firevision/building_state/sensor_layer.hpp"
#include "firevision/core/status.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/time/time.hpp"
#include "firevision/time/time_sync.hpp"

namespace firevision::building_state {

struct WorldStateSnapshot;

inline constexpr std::uint32_t kBuildingDeltaMagic = 0x4656444CU; // "FVDL"
inline constexpr serialization::ContractVersion kBuildingDeltaContractVersion{1U, 0U, 0U};
inline constexpr std::size_t kMaxDeltaBytes = 32U * 1024U * 1024U;

enum class DeltaOp : std::uint8_t {
    Insert = 0U,
    Update = 1U,
    Delete = 2U,
    NoOp = 3U
};

[[nodiscard]] constexpr const char* to_string(DeltaOp op) noexcept {
    switch (op) {
        case DeltaOp::Insert: return "Insert";
        case DeltaOp::Update: return "Update";
        case DeltaOp::Delete: return "Delete";
        case DeltaOp::NoOp: return "NoOp";
    }
    return "NoOp";
}

enum class DeltaEntityKind : std::uint8_t {
    Door = 0U,
    Elevator = 1U,
    Stair = 2U,
    Exit = 3U,
    Occupant = 4U,
    Firefighter = 5U,
    Commander = 6U,
    Sensor = 7U,
    ZoneCondition = 8U,
    HazardRegion = 9U,
    WorldMetadata = 10U
};

enum class ConflictResolutionPolicy : std::uint8_t {
    FailOnConflict = 0U,
    LastWriterWins = 1U,
    KeepBase = 2U
};

template <typename T>
struct EntityDelta {
    DeltaOp op{DeltaOp::NoOp};
    std::uint64_t entity_id{0U};
    std::optional<T> before{};
    std::optional<T> after{};

    [[nodiscard]] bool operator==(const EntityDelta& other) const noexcept {
        return op == other.op && entity_id == other.entity_id &&
               before == other.before && after == other.after;
    }
};

struct DeltaStatistics {
    std::size_t inserts{0U};
    std::size_t updates{0U};
    std::size_t deletes{0U};
    std::size_t noops{0U};
    std::size_t conflicts{0U};
    std::size_t rollbacks{0U};
    std::size_t encoded_bytes{0U};
    std::size_t baseline_entity_count{0U};

    [[nodiscard]] std::size_t total_changed() const noexcept {
        return inserts + updates + deletes;
    }
};

/**
 * @brief Immutable, versioned incremental state diff storing ONLY changed objects (Phase 2.9.5).
 */
struct BuildingStateDelta final : public serialization::Serializable {
    domain::ids::BuildingId building_id{};
    std::uint64_t base_version{0U};
    std::uint64_t target_version{0U};
    std::uint64_t map_revision{0U};
    std::uint64_t delta_sequence{0U};
    time::Timestamp created_at{};

    bool has_time_sync{false};
    time::TimeSyncMetadata time_sync{};

    bool degraded_changed{false};
    bool degraded_before{false};
    bool degraded_after{false};
    std::string degraded_reason_before{};
    std::string degraded_reason_after{};

    // Changed-only entity delta vectors
    std::vector<EntityDelta<DoorDynamicState>> doors{};
    std::vector<EntityDelta<ElevatorDynamicState>> elevators{};
    std::vector<EntityDelta<StairDynamicState>> stairs{};
    std::vector<EntityDelta<ExitDynamicState>> exits{};
    std::vector<EntityDelta<OccupantDynamicState>> occupants{};
    std::vector<EntityDelta<FirefighterDynamicState>> firefighters{};
    std::vector<EntityDelta<CommanderDynamicState>> commanders{};
    std::vector<EntityDelta<SensorRegistrationRecord>> sensors{};
    std::vector<EntityDelta<EnvironmentalZoneCondition>> zone_conditions{};
    std::vector<EntityDelta<HazardRegion>> hazard_regions{};

    BuildingStateDelta() = default;
    BuildingStateDelta(const BuildingStateDelta& other);
    BuildingStateDelta(BuildingStateDelta&& other) noexcept = default;
    BuildingStateDelta& operator=(const BuildingStateDelta& other);
    BuildingStateDelta& operator=(BuildingStateDelta&& other) noexcept = default;
    ~BuildingStateDelta() override = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kBuildingDeltaContractVersion;
    }

    [[nodiscard]] std::size_t total_changes() const noexcept {
        return doors.size() + elevators.size() + stairs.size() + exits.size() +
               occupants.size() + firefighters.size() + commanders.size() +
               sensors.size() + zone_conditions.size() + hazard_regions.size();
    }

    [[nodiscard]] bool is_noop() const noexcept {
        return total_changes() == 0U && !degraded_changed;
    }

    [[nodiscard]] bool operator==(const BuildingStateDelta& other) const noexcept {
        return building_id == other.building_id && base_version == other.base_version &&
               target_version == other.target_version && map_revision == other.map_revision &&
               delta_sequence == other.delta_sequence && created_at == other.created_at &&
               has_time_sync == other.has_time_sync && time_sync == other.time_sync &&
               degraded_changed == other.degraded_changed &&
               degraded_before == other.degraded_before &&
               degraded_after == other.degraded_after &&
               degraded_reason_before == other.degraded_reason_before &&
               degraded_reason_after == other.degraded_reason_after &&
               doors == other.doors && elevators == other.elevators && stairs == other.stairs &&
               exits == other.exits && occupants == other.occupants &&
               firefighters == other.firefighters && commanders == other.commanders &&
               sensors == other.sensors && zone_conditions == other.zone_conditions &&
               hazard_regions == other.hazard_regions;
    }
};

struct DeltaIssue {
    std::string code{};
    DeltaEntityKind entity_kind{DeltaEntityKind::WorldMetadata};
    std::uint64_t entity_id{0U};
    std::string message{};
};

struct DeltaValidationReport {
    bool valid{false};
    std::vector<DeltaIssue> issues{};
};

class DeltaValidator final {
public:
    [[nodiscard]] DeltaValidationReport validate(const BuildingStateDelta& delta) const;
};

class DeltaEncoder final : public serialization::BinarySerializer {
public:
    [[nodiscard]] BuildingStateDelta compute_delta(const WorldStateSnapshot& base,
                                                   const WorldStateSnapshot& target,
                                                   DeltaStatistics* out_stats = nullptr) const;

    [[nodiscard]] core::Result<BuildingStateDelta> compose(
        const BuildingStateDelta& first,
        const BuildingStateDelta& second,
        DeltaStatistics* out_stats = nullptr) const;

    [[nodiscard]] std::vector<std::uint8_t> serialize_bytes(
        const serialization::Serializable& obj) const override;
};

class DeltaDecoder final : public serialization::Deserializer {
public:
    [[nodiscard]] bool deserialize_bytes(const std::vector<std::uint8_t>& data,
                                         serialization::Serializable& out_obj) const override;

    [[nodiscard]] core::Result<BuildingStateDelta> decode_delta(
        const std::vector<std::uint8_t>& data) const;
};

struct DeltaConflict {
    DeltaEntityKind entity_kind{DeltaEntityKind::WorldMetadata};
    std::uint64_t entity_id{0U};
    std::string reason{};
};

struct DeltaMergeResult {
    std::uint64_t resulting_version{0U};
    DeltaStatistics statistics{};
    std::vector<DeltaConflict> conflicts{};
    bool rolled_back{false};
};

class DeltaMerger final {
public:
    [[nodiscard]] core::Result<WorldStateSnapshot> apply(
        const WorldStateSnapshot& base,
        const BuildingStateDelta& delta,
        ConflictResolutionPolicy policy = ConflictResolutionPolicy::FailOnConflict,
        DeltaMergeResult* out_details = nullptr) const;

    [[nodiscard]] core::Result<WorldStateSnapshot> rollback(
        const WorldStateSnapshot& target,
        const BuildingStateDelta& delta,
        DeltaMergeResult* out_details = nullptr) const;
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_DELTA_ENGINE_HPP
