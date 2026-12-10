#ifndef FIREVISION_BUILDING_STATE_DYNAMIC_BUILDING_STATE_HPP
#define FIREVISION_BUILDING_STATE_DYNAMIC_BUILDING_STATE_HPP

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/building_state/building_identity.hpp"
#include "firevision/building_state/static_building_digital_model.hpp"
#include "firevision/core/status.hpp"
#include "firevision/domain/entities.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/events/events.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/time/time.hpp"
#include "firevision/validation/validation.hpp"

namespace firevision::building_state {

inline constexpr std::size_t kMaxDynamicEntities = 131072U;
inline constexpr std::size_t kMaxDynamicHistoryEntries = 1024U;
inline constexpr std::size_t kMaxDynamicStringBytes = 64U;
inline constexpr std::uint32_t kDynamicStateMagic = 0x46564459U; // "FVDY"
inline constexpr serialization::ContractVersion kDynamicStateContractVersion{1U, 0U, 0U};

/**
 * @brief BSM epistemic state vocabulary per DOCS/09-building-state-model.md.
 */
enum class EpistemicLabel : std::uint8_t {
    Unknown = 0U,
    Known = 1U,
    Inferred = 2U,
    Conflicting = 3U,
    Stale = 4U,
    Invalid = 5U,
    Simulated = 6U
};

enum class DoorDynamicStatus : std::uint8_t {
    Unknown = 0U,
    Open = 1U,
    Closed = 2U,
    Locked = 3U,
    Blocked = 4U,
    Breached = 5U
};

enum class ElevatorDynamicStatus : std::uint8_t {
    Unknown = 0U,
    Idle = 1U,
    Moving = 2U,
    FireServiceRecall = 3U,
    OutOfService = 4U,
    Faulted = 5U
};

enum class PassageStatus : std::uint8_t {
    Unknown = 0U,
    Passable = 1U,
    Restricted = 2U,
    Blocked = 3U
};

enum class FirefighterDutyStatus : std::uint8_t {
    Unknown = 0U,
    Staging = 1U,
    Assigned = 2U,
    Engaged = 3U,
    Exiting = 4U,
    NeedsAssistance = 5U
};

/**
 * @brief Provenance, timing, and uncertainty metadata attached to every dynamic state record.
 */
struct DynamicObservationMeta {
    std::string source_id{};
    ProvenanceKind provenance{ProvenanceKind::Unspecified};
    EpistemicLabel epistemic{EpistemicLabel::Unknown};
    double confidence{0.0};
    time::Timestamp event_time{};
    time::Timestamp receive_time{};
    std::uint64_t evidence_id{0U};

    [[nodiscard]] bool operator==(const DynamicObservationMeta& other) const noexcept {
        return source_id == other.source_id && provenance == other.provenance &&
               epistemic == other.epistemic && confidence == other.confidence &&
               event_time == other.event_time && receive_time == other.receive_time &&
               evidence_id == other.evidence_id;
    }
};

struct DoorDynamicState {
    DoorId door_id{};
    DoorDynamicStatus status{DoorDynamicStatus::Unknown};
    DynamicObservationMeta meta{};

    [[nodiscard]] bool operator==(const DoorDynamicState& other) const noexcept {
        return door_id == other.door_id && status == other.status && meta == other.meta;
    }
};

struct ElevatorDynamicState {
    domain::ids::ElevatorId elevator_id{};
    ElevatorDynamicStatus status{ElevatorDynamicStatus::Unknown};
    domain::ids::FloorId current_floor_id{};
    DynamicObservationMeta meta{};

    [[nodiscard]] bool operator==(const ElevatorDynamicState& other) const noexcept {
        return elevator_id == other.elevator_id && status == other.status &&
               current_floor_id == other.current_floor_id && meta == other.meta;
    }
};

struct StairDynamicState {
    domain::ids::StairId stair_id{};
    PassageStatus accessibility{PassageStatus::Unknown};
    DynamicObservationMeta meta{};

    [[nodiscard]] bool operator==(const StairDynamicState& other) const noexcept {
        return stair_id == other.stair_id && accessibility == other.accessibility &&
               meta == other.meta;
    }
};

struct ExitDynamicState {
    domain::ids::ExitId exit_id{};
    PassageStatus availability{PassageStatus::Unknown};
    DynamicObservationMeta meta{};

    [[nodiscard]] bool operator==(const ExitDynamicState& other) const noexcept {
        return exit_id == other.exit_id && availability == other.availability &&
               meta == other.meta;
    }
};

struct OccupantDynamicState {
    domain::ids::OccupantId occupant_id{};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    geometry::Point3D position{};
    std::uint32_t estimated_count{1U};
    bool mobility_impaired{false};
    DynamicObservationMeta meta{};

    [[nodiscard]] bool operator==(const OccupantDynamicState& other) const noexcept {
        return occupant_id == other.occupant_id && floor_id == other.floor_id &&
               zone_id == other.zone_id && position == other.position &&
               estimated_count == other.estimated_count &&
               mobility_impaired == other.mobility_impaired && meta == other.meta;
    }
};

struct FirefighterDynamicState {
    domain::ids::FirefighterId firefighter_id{};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    geometry::Point3D position{};
    std::string callsign{};
    FirefighterDutyStatus duty_status{FirefighterDutyStatus::Unknown};
    DynamicObservationMeta meta{};

    [[nodiscard]] bool operator==(const FirefighterDynamicState& other) const noexcept {
        return firefighter_id == other.firefighter_id && floor_id == other.floor_id &&
               zone_id == other.zone_id && position == other.position &&
               callsign == other.callsign && duty_status == other.duty_status &&
               meta == other.meta;
    }
};

struct CommanderDynamicState {
    domain::ids::CommanderId commander_id{};
    std::string callsign{};
    std::string role{};
    bool on_scene{false};
    DynamicObservationMeta meta{};

    [[nodiscard]] bool operator==(const CommanderDynamicState& other) const noexcept {
        return commander_id == other.commander_id && callsign == other.callsign &&
               role == other.role && on_scene == other.on_scene && meta == other.meta;
    }
};

struct DynamicStateChangeRecord {
    std::uint64_t sequence{0U};
    std::uint64_t bsm_version{0U};
    std::string entity_kind{};
    std::uint64_t entity_id{0U};
    EpistemicLabel resulting_epistemic{EpistemicLabel::Unknown};
    time::Timestamp recorded_at{};
};

/**
 * @brief Immutable value snapshot of time-varying building state (Phase 2.2).
 */
struct DynamicBuildingStateSnapshot final : public serialization::Serializable {
    domain::ids::BuildingId building_id{};
    std::uint64_t version{0U};
    time::Timestamp captured_at{};
    std::vector<DoorDynamicState> doors{};
    std::vector<ElevatorDynamicState> elevators{};
    std::vector<StairDynamicState> stairs{};
    std::vector<ExitDynamicState> exits{};
    std::vector<OccupantDynamicState> occupants{};
    std::vector<FirefighterDynamicState> firefighters{};
    std::vector<CommanderDynamicState> commanders{};

    DynamicBuildingStateSnapshot() = default;
    DynamicBuildingStateSnapshot(const DynamicBuildingStateSnapshot& other);
    DynamicBuildingStateSnapshot(DynamicBuildingStateSnapshot&& other) noexcept = default;
    DynamicBuildingStateSnapshot& operator=(const DynamicBuildingStateSnapshot& other);
    DynamicBuildingStateSnapshot& operator=(DynamicBuildingStateSnapshot&& other) noexcept = default;
    ~DynamicBuildingStateSnapshot() override = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kDynamicStateContractVersion;
    }

    [[nodiscard]] bool operator==(const DynamicBuildingStateSnapshot& other) const noexcept {
        return building_id == other.building_id && version == other.version &&
               captured_at == other.captured_at && doors == other.doors &&
               elevators == other.elevators && stairs == other.stairs &&
               exits == other.exits && occupants == other.occupants &&
               firefighters == other.firefighters && commanders == other.commanders;
    }
};

/**
 * @brief Thread-safe, bounded manager of dynamic building entity states (no MOC mission authority).
 */
class DynamicBuildingStateTracker {
public:
    DynamicBuildingStateTracker(const StaticBuildingDigitalModel& static_model,
                                time::Duration freshness_limit,
                                events::EventDispatcher* dispatcher = nullptr);

    [[nodiscard]] core::Status update_door(const DoorDynamicState& update);
    [[nodiscard]] core::Status update_elevator(const ElevatorDynamicState& update);
    [[nodiscard]] core::Status update_stair(const StairDynamicState& update);
    [[nodiscard]] core::Status update_exit(const ExitDynamicState& update);
    [[nodiscard]] core::Status update_occupant(const OccupantDynamicState& update);
    [[nodiscard]] core::Status update_firefighter(const FirefighterDynamicState& update);
    [[nodiscard]] core::Status update_commander(const CommanderDynamicState& update);

    void mark_stale_entries(const time::Timestamp& now);
    [[nodiscard]] core::Status restore_snapshot(const DynamicBuildingStateSnapshot& snapshot);

    [[nodiscard]] DynamicBuildingStateSnapshot snapshot(const time::Timestamp& now) const;
    [[nodiscard]] std::optional<DoorDynamicState> find_door(DoorId id) const;
    [[nodiscard]] std::optional<ElevatorDynamicState> find_elevator(domain::ids::ElevatorId id) const;
    [[nodiscard]] std::optional<StairDynamicState> find_stair(domain::ids::StairId id) const;
    [[nodiscard]] std::optional<ExitDynamicState> find_exit(domain::ids::ExitId id) const;
    [[nodiscard]] std::optional<OccupantDynamicState> find_occupant(domain::ids::OccupantId id) const;
    [[nodiscard]] std::optional<FirefighterDynamicState> find_firefighter(domain::ids::FirefighterId id) const;
    [[nodiscard]] std::optional<CommanderDynamicState> find_commander(domain::ids::CommanderId id) const;
    [[nodiscard]] std::vector<DynamicStateChangeRecord> recent_history() const;
    [[nodiscard]] std::uint64_t current_version() const noexcept;

private:
    core::Status validate_meta(const DynamicObservationMeta& meta) const;
    void record_change(const std::string& kind,
                       std::uint64_t entity_id,
                       EpistemicLabel epistemic,
                       const time::Timestamp& at);

    const StaticBuildingDigitalModel& static_model_;
    time::Duration freshness_limit_;
    events::EventDispatcher* dispatcher_{nullptr};

    mutable std::mutex mutex_;
    std::uint64_t version_{0U};
    std::uint64_t event_sequence_{0U};
    std::map<DoorId, DoorDynamicState> doors_;
    std::map<domain::ids::ElevatorId, ElevatorDynamicState> elevators_;
    std::map<domain::ids::StairId, StairDynamicState> stairs_;
    std::map<domain::ids::ExitId, ExitDynamicState> exits_;
    std::map<domain::ids::OccupantId, OccupantDynamicState> occupants_;
    std::map<domain::ids::FirefighterId, FirefighterDynamicState> firefighters_;
    std::map<domain::ids::CommanderId, CommanderDynamicState> commanders_;
    std::deque<DynamicStateChangeRecord> history_;
};

class DynamicBuildingStateValidator final : public validation::Validator<DynamicBuildingStateSnapshot> {
public:
    explicit DynamicBuildingStateValidator(
        const StaticBuildingDigitalModel* static_model = nullptr) noexcept;

    void add_rule(const validation::ValidationRule<DynamicBuildingStateSnapshot>& rule) override;
    [[nodiscard]] validation::ValidationReport validate(
        const DynamicBuildingStateSnapshot& subject,
        const validation::ValidationContext& context) const override;

private:
    const StaticBuildingDigitalModel* static_model_{nullptr};
    std::vector<const validation::ValidationRule<DynamicBuildingStateSnapshot>*> custom_rules_;
};

class DynamicBuildingStateSerializer final : public serialization::BinarySerializer,
                                             public serialization::Deserializer {
public:
    [[nodiscard]] std::vector<std::uint8_t> serialize_bytes(
        const serialization::Serializable& obj) const override;

    [[nodiscard]] bool deserialize_bytes(const std::vector<std::uint8_t>& data,
                                         serialization::Serializable& out_obj) const override;
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_DYNAMIC_BUILDING_STATE_HPP
