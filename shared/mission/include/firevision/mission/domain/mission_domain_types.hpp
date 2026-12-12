#ifndef FIREVISION_MISSION_DOMAIN_MISSION_DOMAIN_TYPES_HPP
#define FIREVISION_MISSION_DOMAIN_MISSION_DOMAIN_TYPES_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "firevision/domain/ids/ids.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/mission/mission_types.hpp"
#include "firevision/sensors/ai_decision_types.hpp"
#include "firevision/sensors/firefighter_twin_types.hpp"
#include "firevision/sensors/hazard_engine_types.hpp"
#include "firevision/sensors/occupancy_types.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/simulation/simulation_types.hpp"
#include "firevision/time/time.hpp"
#include "firevision/time/time_sync.hpp"

namespace firevision::mission {

// 1. MissionID
using MissionID = domain::ids::MissionId;

// 2. MissionStatus (13-state validated FSM)
enum class MissionStatus : std::uint8_t {
    Created = 0U,
    Queued = 1U,
    Assigned = 2U,
    Accepted = 3U,
    Executing = 4U,
    Waiting = 5U,
    Paused = 6U,
    Blocked = 7U,
    Replanned = 8U,
    Completed = 9U,
    Cancelled = 10U,
    Failed = 11U,
    TimedOut = 12U
};

inline constexpr std::size_t kMissionStatusCount = 13U;

[[nodiscard]] constexpr const char* to_string(MissionStatus st) noexcept {
    switch (st) {
        case MissionStatus::Created: return "Created";
        case MissionStatus::Queued: return "Queued";
        case MissionStatus::Assigned: return "Assigned";
        case MissionStatus::Accepted: return "Accepted";
        case MissionStatus::Executing: return "Executing";
        case MissionStatus::Waiting: return "Waiting";
        case MissionStatus::Paused: return "Paused";
        case MissionStatus::Blocked: return "Blocked";
        case MissionStatus::Replanned: return "Replanned";
        case MissionStatus::Completed: return "Completed";
        case MissionStatus::Cancelled: return "Cancelled";
        case MissionStatus::Failed: return "Failed";
        case MissionStatus::TimedOut: return "TimedOut";
    }
    return "Created";
}

[[nodiscard]] constexpr bool is_terminal_status(MissionStatus st) noexcept {
    return st == MissionStatus::Completed || st == MissionStatus::Cancelled ||
           st == MissionStatus::Failed || st == MissionStatus::TimedOut;
}

// 3. MissionPriority
enum class MissionPriority : std::uint8_t {
    Routine = 0U,
    Low = 1U,
    Medium = 2U,
    High = 3U,
    Critical = 4U,
    ImmediateLifeSafety = 5U
};

[[nodiscard]] constexpr const char* to_string(MissionPriority p) noexcept {
    switch (p) {
        case MissionPriority::Routine: return "Routine";
        case MissionPriority::Low: return "Low";
        case MissionPriority::Medium: return "Medium";
        case MissionPriority::High: return "High";
        case MissionPriority::Critical: return "Critical";
        case MissionPriority::ImmediateLifeSafety: return "ImmediateLifeSafety";
    }
    return "Routine";
}

// 9 Mission Categories (Phase 6.5)
enum class MissionKind : std::uint8_t {
    Search = 0U,
    Rescue = 1U,
    Suppression = 2U,
    Evacuation = 3U,
    Medical = 4U,
    Containment = 5U,
    Isolation = 6U,
    Recon = 7U,
    Monitor = 8U
};

inline constexpr std::size_t kMissionKindCount = 9U;

[[nodiscard]] constexpr const char* to_string(MissionKind k) noexcept {
    switch (k) {
        case MissionKind::Search: return "Search";
        case MissionKind::Rescue: return "Rescue";
        case MissionKind::Suppression: return "Suppression";
        case MissionKind::Evacuation: return "Evacuation";
        case MissionKind::Medical: return "Medical";
        case MissionKind::Containment: return "Containment";
        case MissionKind::Isolation: return "Isolation";
        case MissionKind::Recon: return "Recon";
        case MissionKind::Monitor: return "Monitor";
    }
    return "Search";
}

// Victim Priority Buckets (Phase 6.2)
enum class VictimPriorityBucket : std::uint8_t {
    Critical = 0U,
    High = 1U,
    Medium = 2U,
    Low = 3U,
    AlreadySafe = 4U,
    AlreadyRescued = 5U,
    Missing = 6U,
    Trapped = 7U
};

inline constexpr std::size_t kVictimPriorityBucketCount = 8U;

[[nodiscard]] constexpr const char* to_string(VictimPriorityBucket b) noexcept {
    switch (b) {
        case VictimPriorityBucket::Critical: return "Critical";
        case VictimPriorityBucket::High: return "High";
        case VictimPriorityBucket::Medium: return "Medium";
        case VictimPriorityBucket::Low: return "Low";
        case VictimPriorityBucket::AlreadySafe: return "AlreadySafe";
        case VictimPriorityBucket::AlreadyRescued: return "AlreadyRescued";
        case VictimPriorityBucket::Missing: return "Missing";
        case VictimPriorityBucket::Trapped: return "Trapped";
    }
    return "Low";
}

// 11 Command Recommendation Kinds (Phase 6.8 — advisory only, never executed directly)
enum class CommandRecommendationKind : std::uint8_t {
    EvacuateFloor = 0U,
    SealZone = 1U,
    VentilateArea = 2U,
    DeployAdditionalCrew = 3U,
    RequestMedical = 4U,
    AvoidCorridor = 5U,
    UseStaircase = 6U,
    CloseElevator = 7U,
    SearchRoom = 8U,
    DelayEntry = 9U,
    ImmediateWithdrawal = 10U
};

inline constexpr std::size_t kCommandRecommendationKindCount = 11U;

[[nodiscard]] constexpr const char* to_string(CommandRecommendationKind c) noexcept {
    switch (c) {
        case CommandRecommendationKind::EvacuateFloor: return "EvacuateFloor";
        case CommandRecommendationKind::SealZone: return "SealZone";
        case CommandRecommendationKind::VentilateArea: return "VentilateArea";
        case CommandRecommendationKind::DeployAdditionalCrew: return "DeployAdditionalCrew";
        case CommandRecommendationKind::RequestMedical: return "RequestMedical";
        case CommandRecommendationKind::AvoidCorridor: return "AvoidCorridor";
        case CommandRecommendationKind::UseStaircase: return "UseStaircase";
        case CommandRecommendationKind::CloseElevator: return "CloseElevator";
        case CommandRecommendationKind::SearchRoom: return "SearchRoom";
        case CommandRecommendationKind::DelayEntry: return "DelayEntry";
        case CommandRecommendationKind::ImmediateWithdrawal: return "ImmediateWithdrawal";
    }
    return "SearchRoom";
}

enum class MissionDependencyKind : std::uint8_t {
    Requires = 0U,
    Blocks = 1U,
    Follows = 2U,
    Informs = 3U,
    ResourceConflict = 4U
};

enum class MissionEventKind : std::uint8_t {
    MissionCreation = 0U,
    MissionAssignment = 1U,
    MissionAcceptance = 2U,
    ExecutionUpdate = 3U,
    MissionReplanning = 4U,
    MissionCompletion = 5U,
    MissionFailure = 6U,
    MissionCancellation = 7U,
    CommandRecommended = 8U,
    CommandAcknowledged = 9U
};

// Monotonic 6-domain version vector (Phase 6.1 / Audit §3.2)
struct MissionVersionSet {
    std::uint64_t mission_version{0U};
    std::uint64_t assignment_version{0U};
    std::uint64_t route_version{0U};
    std::uint64_t decision_version{0U};
    std::uint64_t recommendation_version{0U};
    std::uint64_t snapshot_version{0U};

    [[nodiscard]] bool operator==(const MissionVersionSet& other) const noexcept;
};

// 4. MissionObjective
struct MissionObjective {
    std::string title{};
    std::string description{};
    domain::ids::FloorId target_floor_id{};
    domain::ids::RoomId target_room_id{};
    domain::ids::ZoneId target_zone_id{};
    domain::ids::ExitId target_exit_id{};
    domain::ids::OccupantId target_victim_id{};
    double target_duration_s{120.0};

    [[nodiscard]] bool operator==(const MissionObjective& other) const noexcept;
};

// 5. MissionAssignment
struct MissionAssignment {
    std::uint64_t assignment_id{0U};
    MissionID mission_id{};
    domain::ids::FirefighterId primary_firefighter_id{};
    std::vector<domain::ids::FirefighterId> backup_firefighter_ids{};
    domain::ids::FirefighterId rit_firefighter_id{};
    std::string team_callsign{};
    std::uint64_t assignment_version{1U};
    double workload_score{0.0};
    double estimated_scba_margin_s{0.0};
    std::string rationale{};

    MissionAssignment() = default;
    ~MissionAssignment() = default;
    MissionAssignment(const MissionAssignment& other);
    MissionAssignment& operator=(const MissionAssignment& other);
    MissionAssignment(MissionAssignment&&) noexcept = default;
    MissionAssignment& operator=(MissionAssignment&&) noexcept = default;

    [[nodiscard]] bool operator==(const MissionAssignment& other) const noexcept;
};

// 6. MissionResult
struct MissionResult {
    MissionID mission_id{};
    MissionStatus terminal_status{MissionStatus::Completed};
    time::Timestamp completed_at{};
    double actual_duration_s{0.0};
    std::uint32_t victims_rescued{0U};
    bool success{false};
    std::string summary{};

    [[nodiscard]] bool operator==(const MissionResult& other) const noexcept;
};

// 7. MissionMetadata
struct MissionMetadata {
    serialization::ContractVersion schema_version{kMissionContractVersion};
    time::Timestamp created_at{};
    time::Timestamp updated_at{};
    std::uint64_t creation_tick{0U};
    std::string decision_source{"firevision.mission.planner"};
    std::string environment_tag{simulation::kSimulatedEnvironmentTag};
    bool replay_mode{false};

    [[nodiscard]] bool operator==(const MissionMetadata& other) const noexcept;
};

// 8. VictimProfile
struct VictimProfile {
    domain::ids::OccupantId victim_id{};
    sensors::TrackedPersonRole role{sensors::TrackedPersonRole::People};
    domain::ids::FloorId floor_id{};
    domain::ids::RoomId room_id{};
    geometry::Point3D position{};

    VictimPriorityBucket bucket{VictimPriorityBucket::Low};
    double priority_score{0.0};
    double survivability{1.0};
    double estimated_rescue_time_s{0.0};
    double danger_index{0.0};

    double medical_severity{0.0};
    double smoke_density{0.0};
    double temperature_k{295.15};
    double co_ppm{0.0};
    double visibility_m{30.0};
    double collapse_risk{0.0};
    double distance_to_exit_m{0.0};

    bool accessible{true};
    bool trapped{false};
    bool collapsed{false};
    bool rescued{false};
    bool safe{false};
    bool missing{false};

    [[nodiscard]] bool operator==(const VictimProfile& other) const noexcept;
};

// 9. ResponderProfile
struct ResponderProfile {
    domain::ids::FirefighterId responder_id{};
    std::string callsign{};
    domain::ids::FloorId floor_id{};
    domain::ids::RoomId room_id{};
    geometry::Point3D position{};

    double scba_pressure_bar{290.0};
    double scba_remaining_s{1800.0};
    sensors::FirefighterBiometricHealth biometric_health{
        sensors::FirefighterBiometricHealth::Nominal};
    double heart_rate_bpm{85.0};
    double core_temperature_c{37.0};
    sensors::FirefighterMissionStatus current_status{
        sensors::FirefighterMissionStatus::Standby};

    bool scba_unit_ok{true};
    bool pass_armed{true};
    bool thermal_imager_ok{true};
    bool forcible_entry_tool{true};
    bool rit_capable{true};
    bool available{true};
    std::uint32_t active_mission_count{0U};

    [[nodiscard]] bool operator==(const ResponderProfile& other) const noexcept;
};

// 10. MissionZone
struct MissionZone {
    domain::ids::ZoneId zone_id{};
    domain::ids::FloorId floor_id{};
    std::vector<domain::ids::RoomId> room_ids{};
    double hazard_score{0.0};
    double evacuation_urgency{0.0};
    bool tenable{true};
    bool isolated{false};

    MissionZone() = default;
    ~MissionZone() = default;
    MissionZone(const MissionZone& other);
    MissionZone& operator=(const MissionZone& other);
    MissionZone(MissionZone&&) noexcept = default;
    MissionZone& operator=(MissionZone&&) noexcept = default;

    [[nodiscard]] bool operator==(const MissionZone& other) const noexcept;
};

// 11. MissionCheckpoint
struct MissionCheckpoint {
    std::uint64_t checkpoint_id{0U};
    MissionID mission_id{};
    std::string label{};
    std::uint64_t tick_index{0U};
    time::Timestamp timestamp{};
    double progress_ratio{0.0};
    MissionStatus status{MissionStatus::Created};

    [[nodiscard]] bool operator==(const MissionCheckpoint& other) const noexcept;
};

// 12. MissionProgress
struct MissionProgress {
    double completion_ratio{0.0};
    double elapsed_s{0.0};
    double remaining_estimate_s{0.0};
    std::uint32_t steps_completed{0U};
    std::uint32_t steps_total{1U};

    [[nodiscard]] bool operator==(const MissionProgress& other) const noexcept;
};

// 13. MissionStatistics
struct MissionStatistics {
    std::size_t total_missions{0U};
    std::size_t active_missions{0U};
    std::size_t completed_missions{0U};
    std::size_t failed_missions{0U};
    std::size_t blocked_missions{0U};
    std::size_t replanned_missions{0U};
    std::size_t critical_victims{0U};
    std::size_t assigned_responders{0U};
    double average_confidence{1.0};
    double last_update_duration_us{0.0};

    [[nodiscard]] bool operator==(const MissionStatistics& other) const noexcept;
};

// 14. MissionConstraints
struct MissionConstraints {
    time::Timestamp deadline{};
    double max_exposure_risk{0.85};
    double min_scba_margin_s{300.0};
    bool requires_backup{true};
    bool requires_rit{true};
    bool require_thermal_imager{false};
    bool require_forcible_entry{false};
    std::vector<domain::ids::RoomId> blocked_room_ids{};

    MissionConstraints() = default;
    ~MissionConstraints() = default;
    MissionConstraints(const MissionConstraints& other);
    MissionConstraints& operator=(const MissionConstraints& other);
    MissionConstraints(MissionConstraints&&) noexcept = default;
    MissionConstraints& operator=(MissionConstraints&&) noexcept = default;

    [[nodiscard]] bool operator==(const MissionConstraints& other) const noexcept;
};

// 19. MissionScore
struct MissionScore {
    double overall_score{0.0};
    double urgency_score{0.0};
    double feasibility_score{1.0};
    double safety_margin_score{1.0};
    double confidence{1.0};

    [[nodiscard]] bool operator==(const MissionScore& other) const noexcept;
};

// 20. MissionRisk
struct MissionRisk {
    double exposure_risk{0.0};
    double collapse_risk{0.0};
    double thermal_risk{0.0};
    double smoke_toxicity_risk{0.0};
    double scba_depletion_risk{0.0};
    double composite_risk{0.0};

    [[nodiscard]] bool operator==(const MissionRisk& other) const noexcept;
};

// 21. MissionReason
struct MissionReason {
    std::string reason_code{};
    std::string summary{};
    std::string category{};

    [[nodiscard]] bool operator==(const MissionReason& other) const noexcept;
};

// 24. MissionDecision (Explainable AI Envelope)
struct MissionDecision {
    std::uint64_t decision_id{0U};
    double confidence_score{1.0};
    std::vector<std::string> evidence_list{};
    std::vector<std::uint64_t> supporting_sensors{};
    std::vector<std::uint64_t> supporting_hazards{};
    std::vector<MissionReason> reason_codes{};
    time::Timestamp decision_timestamp{};
    std::uint64_t decision_version{1U};
    std::string decision_source{"rule-based-planner-v1"};

    MissionDecision() = default;
    ~MissionDecision() = default;
    MissionDecision(const MissionDecision& other);
    MissionDecision& operator=(const MissionDecision& other);
    MissionDecision(MissionDecision&&) noexcept = default;
    MissionDecision& operator=(MissionDecision&&) noexcept = default;

    [[nodiscard]] bool operator==(const MissionDecision& other) const noexcept;
};

// 27. MissionDependency
struct MissionDependency {
    MissionID from_mission_id{};
    MissionID to_mission_id{};
    MissionDependencyKind kind{MissionDependencyKind::Requires};
    std::string rationale{};

    [[nodiscard]] bool operator==(const MissionDependency& other) const noexcept;
};

// 16. MissionState (Immutable when embedded inside MissionSnapshot)
struct MissionState {
    MissionID mission_id{};
    MissionID parent_mission_id{};
    std::vector<MissionID> child_mission_ids{};
    std::vector<MissionDependency> dependencies{};

    MissionKind kind{MissionKind::Search};
    MissionPriority priority{MissionPriority::Medium};
    MissionStatus status{MissionStatus::Created};

    MissionObjective objective{};
    MissionConstraints constraints{};
    MissionProgress progress{};
    MissionRisk risk{};
    MissionScore score{};
    MissionDecision decision{};
    MissionMetadata metadata{};
    std::uint64_t version{1U};

    MissionState() = default;
    ~MissionState() = default;
    MissionState(const MissionState& other);
    MissionState& operator=(const MissionState& other);
    MissionState(MissionState&&) noexcept = default;
    MissionState& operator=(MissionState&&) noexcept = default;

    [[nodiscard]] bool operator==(const MissionState& other) const noexcept;
};

// 17. MissionCommand (Strictly advisory — never directly actuates hardware/services)
struct MissionCommand {
    std::uint64_t command_id{0U};
    CommandRecommendationKind kind{CommandRecommendationKind::SearchRoom};
    domain::ids::FloorId target_floor_id{};
    domain::ids::RoomId target_room_id{};
    domain::ids::ZoneId target_zone_id{};
    bool advisory_only{true};
    std::string reason{};
    MissionPriority priority{MissionPriority::Medium};
    double confidence{1.0};

    [[nodiscard]] bool operator==(const MissionCommand& other) const noexcept;
};

// 18. MissionRecommendation
struct MissionRecommendation {
    std::uint64_t recommendation_id{0U};
    CommandRecommendationKind kind{CommandRecommendationKind::SearchRoom};
    MissionCommand command{};
    std::string reason{};
    double confidence{1.0};
    std::vector<std::string> evidence_list{};
    std::vector<std::uint64_t> supporting_sensors{};
    std::vector<std::uint64_t> supporting_hazards{};
    std::vector<MissionReason> reason_codes{};
    MissionPriority priority{MissionPriority::Medium};
    MissionRisk risk{};
    std::uint64_t recommendation_version{1U};
    time::Timestamp issued_at{};
    time::Duration ttl{time::Duration::from_seconds(60)};
    bool acknowledged{false};
    std::string advisory_disclaimer{
        "Advisory decision-support recommendation only; human/command authorization required."};

    MissionRecommendation() = default;
    ~MissionRecommendation() = default;
    MissionRecommendation(const MissionRecommendation& other);
    MissionRecommendation& operator=(const MissionRecommendation& other);
    MissionRecommendation(MissionRecommendation&&) noexcept = default;
    MissionRecommendation& operator=(MissionRecommendation&&) noexcept = default;

    [[nodiscard]] bool operator==(const MissionRecommendation& other) const noexcept;
};

// 22. MissionTimelineEntry
struct MissionTimelineEntry {
    std::uint64_t sequence_number{0U};
    MissionEventKind event_kind{MissionEventKind::MissionCreation};
    MissionID mission_id{};
    MissionStatus from_status{MissionStatus::Created};
    MissionStatus to_status{MissionStatus::Created};
    time::Timestamp timestamp{};
    std::uint64_t simulation_tick{0U};
    std::string reason{};
    std::string actor{"system"};

    [[nodiscard]] bool operator==(const MissionTimelineEntry& other) const noexcept;
};

// 23. MissionEvent
struct MissionEvent {
    std::uint64_t event_id{0U};
    MissionID mission_id{};
    MissionEventKind event_kind{MissionEventKind::MissionCreation};
    MissionPriority priority{MissionPriority::Medium};
    time::Timestamp timestamp{};
    std::string source{"firevision.mission"};
    std::string summary{};

    [[nodiscard]] bool operator==(const MissionEvent& other) const noexcept;
};

// 25. MissionOutcome
struct MissionOutcome {
    MissionID mission_id{};
    MissionResult result{};
    MissionScore final_score{};
    std::string lessons_learned{};

    [[nodiscard]] bool operator==(const MissionOutcome& other) const noexcept;
};

// 26. MissionGraph
struct MissionGraph {
    std::uint64_t graph_version{1U};
    std::vector<MissionID> nodes{};
    std::vector<MissionDependency> edges{};

    MissionGraph() = default;
    ~MissionGraph() = default;
    MissionGraph(const MissionGraph& other);
    MissionGraph& operator=(const MissionGraph& other);
    MissionGraph(MissionGraph&&) noexcept = default;
    MissionGraph& operator=(MissionGraph&&) noexcept = default;

    [[nodiscard]] bool operator==(const MissionGraph& other) const noexcept;
};

// 28. MissionPlannerState
struct MissionPlannerState {
    std::uint64_t plan_version{0U};
    MissionVersionSet versions{};
    std::size_t active_mission_count{0U};
    std::uint64_t replan_count{0U};
    bool initialized{false};

    [[nodiscard]] bool operator==(const MissionPlannerState& other) const noexcept;
};

// 29. MissionExecutionState
struct MissionExecutionState {
    MissionID mission_id{};
    MissionStatus status{MissionStatus::Created};
    time::Timestamp started_at{};
    time::Timestamp last_tick_at{};
    std::uint32_t retry_count{0U};
    std::string blocked_reason{};

    [[nodiscard]] bool operator==(const MissionExecutionState& other) const noexcept;
};

// 30. MissionHistory
struct MissionHistory {
    MissionID mission_id{};
    std::vector<MissionTimelineEntry> entries{};
    std::vector<MissionCheckpoint> checkpoints{};

    MissionHistory() = default;
    ~MissionHistory() = default;
    MissionHistory(const MissionHistory& other);
    MissionHistory& operator=(const MissionHistory& other);
    MissionHistory(MissionHistory&&) noexcept = default;
    MissionHistory& operator=(MissionHistory&&) noexcept = default;

    [[nodiscard]] bool operator==(const MissionHistory& other) const noexcept;
};

// 31. MissionRecorderMetadata
struct MissionRecorderMetadata {
    std::string recorder_id{"mission-timeline-recorder"};
    serialization::ContractVersion contract_version{kMissionContractVersion};
    time::Timestamp started_at{};
    std::uint64_t entry_count{0U};
    bool append_only{true};
    std::uint64_t last_checksum_fnv1a{0U};

    [[nodiscard]] bool operator==(const MissionRecorderMetadata& other) const noexcept;
};

// 32. MissionReplayMetadata
struct MissionReplayMetadata {
    bool replay_mode_read_only{false};
    std::string source_trace_id{};
    std::uint64_t replay_tick{0U};
    std::uint64_t total_recorded_ticks{0U};
    double replay_rate{1.0};
    bool integrity_verified{true};

    [[nodiscard]] bool operator==(const MissionReplayMetadata& other) const noexcept;
};

// Immutable Read-Only Input Container (Phase 2/3/4/5 -> Phase 6 boundary)
struct MissionInputSnapshot {
    domain::ids::BuildingId building_id{};
    std::uint64_t bsm_version{0U};
    std::uint64_t simulation_tick{0U};
    time::Timestamp timestamp{};
    time::TimeSyncMetadata time_sync{};
    std::string environment_tag{simulation::kSimulatedEnvironmentTag};

    std::vector<sensors::DecisionGraphNode> graph_nodes{};
    std::vector<sensors::DecisionGraphEdge> graph_edges{};
    std::vector<sensors::RoomHazardAssessment> hazard_assessments{};
    std::vector<VictimProfile> victims{};
    std::vector<ResponderProfile> responders{};
    std::vector<MissionZone> zones{};

    MissionInputSnapshot() = default;
    ~MissionInputSnapshot() = default;
    MissionInputSnapshot(const MissionInputSnapshot& other);
    MissionInputSnapshot& operator=(const MissionInputSnapshot& other);
    MissionInputSnapshot(MissionInputSnapshot&&) noexcept = default;
    MissionInputSnapshot& operator=(MissionInputSnapshot&&) noexcept = default;
};

// 15. MissionSnapshot (Atomic, immutable published output of Phase 6)
struct MissionSnapshot final : public serialization::Serializable {
    MissionVersionSet versions{};
    time::Timestamp timestamp{};
    std::uint64_t simulation_tick{0U};
    std::string environment_tag{simulation::kSimulatedEnvironmentTag};

    std::vector<MissionState> mission_list{};
    MissionGraph graph{};
    std::vector<MissionAssignment> assignments{};
    std::vector<VictimProfile> victim_priorities{};
    std::vector<sensors::RouteRecommendation> route_plans{};
    std::vector<MissionRecommendation> recommendation_list{};
    std::vector<MissionDecision> decision_evidence{};
    double average_confidence{1.0};
    MissionStatistics statistics{};
    MissionReplayMetadata replay_metadata{};

    MissionSnapshot() = default;
    ~MissionSnapshot() override = default;
    MissionSnapshot(const MissionSnapshot& other);
    MissionSnapshot& operator=(const MissionSnapshot& other);
    MissionSnapshot(MissionSnapshot&&) noexcept = default;
    MissionSnapshot& operator=(MissionSnapshot&&) noexcept = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kMissionContractVersion;
    }

    [[nodiscard]] bool operator==(const MissionSnapshot& other) const noexcept;
};

} // namespace firevision::mission

#endif // FIREVISION_MISSION_DOMAIN_MISSION_DOMAIN_TYPES_HPP
