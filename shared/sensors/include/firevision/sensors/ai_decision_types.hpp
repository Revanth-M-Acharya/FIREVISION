#ifndef FIREVISION_SENSORS_AI_DECISION_TYPES_HPP
#define FIREVISION_SENSORS_AI_DECISION_TYPES_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/sensors/ai_risk_types.hpp"
#include "firevision/sensors/fire_prediction_types.hpp"
#include "firevision/sensors/firefighter_twin_types.hpp"
#include "firevision/sensors/hazard_engine_types.hpp"
#include "firevision/sensors/occupancy_types.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/time/time.hpp"

namespace firevision::sensors {

inline constexpr std::uint32_t kAiDecisionMagic = 0x46564144U; // "FVAD"
inline constexpr serialization::ContractVersion kAiDecisionContractVersion{1U, 0U, 0U};

enum class DecisionNodeKind : std::uint8_t {
    Room = 0U,
    Corridor = 1U,
    Stairwell = 2U,
    RefugeArea = 3U,
    ExitExterior = 4U,
    UtilityHub = 5U
};

[[nodiscard]] constexpr const char* to_string(DecisionNodeKind kind) noexcept {
    switch (kind) {
        case DecisionNodeKind::Room: return "Room";
        case DecisionNodeKind::Corridor: return "Corridor";
        case DecisionNodeKind::Stairwell: return "Stairwell";
        case DecisionNodeKind::RefugeArea: return "RefugeArea";
        case DecisionNodeKind::ExitExterior: return "ExitExterior";
        case DecisionNodeKind::UtilityHub: return "UtilityHub";
    }
    return "Room";
}

enum class DecisionEdgeKind : std::uint8_t {
    CorridorLink = 0U,
    DoorPortal = 1U,
    FireBarrierDoor = 2U,
    StairTransition = 3U,
    ExitPortal = 4U
};

[[nodiscard]] constexpr const char* to_string(DecisionEdgeKind kind) noexcept {
    switch (kind) {
        case DecisionEdgeKind::CorridorLink: return "CorridorLink";
        case DecisionEdgeKind::DoorPortal: return "DoorPortal";
        case DecisionEdgeKind::FireBarrierDoor: return "FireBarrierDoor";
        case DecisionEdgeKind::StairTransition: return "StairTransition";
        case DecisionEdgeKind::ExitPortal: return "ExitPortal";
    }
    return "CorridorLink";
}

enum class IsolationActuatorKind : std::uint8_t {
    FireDoor = 0U,
    HvacSmokeDamper = 1U,
    ElectricalBreaker = 2U,
    GasShutoffValve = 3U,
    WaterMainValve = 4U
};

[[nodiscard]] constexpr const char* to_string(IsolationActuatorKind kind) noexcept {
    switch (kind) {
        case IsolationActuatorKind::FireDoor: return "FireDoor";
        case IsolationActuatorKind::HvacSmokeDamper: return "HvacSmokeDamper";
        case IsolationActuatorKind::ElectricalBreaker: return "ElectricalBreaker";
        case IsolationActuatorKind::GasShutoffValve: return "GasShutoffValve";
        case IsolationActuatorKind::WaterMainValve: return "WaterMainValve";
    }
    return "FireDoor";
}

enum class RouteProfile : std::uint8_t {
    FastestDirect = 0U,
    SafestMinHazard = 1U,
    FirefighterTactical = 2U
};

[[nodiscard]] constexpr const char* to_string(RouteProfile p) noexcept {
    switch (p) {
        case RouteProfile::FastestDirect: return "FastestDirect";
        case RouteProfile::SafestMinHazard: return "SafestMinHazard";
        case RouteProfile::FirefighterTactical: return "FirefighterTactical";
    }
    return "FastestDirect";
}

enum class RouteEvaluationStatus : std::uint8_t {
    OptimalSafe = 0U,
    SuboptimalHazardExposed = 1U,
    DegradedPassable = 2U,
    BlockedUnsurvivable = 3U,
    NoRouteAvailable = 4U
};

[[nodiscard]] constexpr const char* to_string(RouteEvaluationStatus st) noexcept {
    switch (st) {
        case RouteEvaluationStatus::OptimalSafe: return "OptimalSafe";
        case RouteEvaluationStatus::SuboptimalHazardExposed: return "SuboptimalHazardExposed";
        case RouteEvaluationStatus::DegradedPassable: return "DegradedPassable";
        case RouteEvaluationStatus::BlockedUnsurvivable: return "BlockedUnsurvivable";
        case RouteEvaluationStatus::NoRouteAvailable: return "NoRouteAvailable";
    }
    return "NoRouteAvailable";
}

enum class RouteBlockCause : std::uint8_t {
    None = 0U,
    ManualBlock = 1U,
    StructuralCollapse = 2U,
    ExplosionRisk = 3U,
    FlashoverUnsurvivable = 4U,
    SmokeTenabilityExceeded = 5U,
    ImminentFireArrival = 6U,
    EgressObstructed = 7U
};

[[nodiscard]] constexpr const char* to_string(RouteBlockCause c) noexcept {
    switch (c) {
        case RouteBlockCause::None: return "None";
        case RouteBlockCause::ManualBlock: return "ManualBlock";
        case RouteBlockCause::StructuralCollapse: return "StructuralCollapse";
        case RouteBlockCause::ExplosionRisk: return "ExplosionRisk";
        case RouteBlockCause::FlashoverUnsurvivable: return "FlashoverUnsurvivable";
        case RouteBlockCause::SmokeTenabilityExceeded: return "SmokeTenabilityExceeded";
        case RouteBlockCause::ImminentFireArrival: return "ImminentFireArrival";
        case RouteBlockCause::EgressObstructed: return "EgressObstructed";
    }
    return "None";
}

enum class ReplanTriggerReason : std::uint8_t {
    InitialPlan = 0U,
    BlockedRouteDetected = 1U,
    FireSpreadAccelerated = 2U,
    OccupantStalledOrTrapped = 3U,
    FirefighterMaydayOrLowAir = 4U,
    RiskEscalation = 5U,
    ManualOverride = 6U
};

[[nodiscard]] constexpr const char* to_string(ReplanTriggerReason r) noexcept {
    switch (r) {
        case ReplanTriggerReason::InitialPlan: return "InitialPlan";
        case ReplanTriggerReason::BlockedRouteDetected: return "BlockedRouteDetected";
        case ReplanTriggerReason::FireSpreadAccelerated: return "FireSpreadAccelerated";
        case ReplanTriggerReason::OccupantStalledOrTrapped: return "OccupantStalledOrTrapped";
        case ReplanTriggerReason::FirefighterMaydayOrLowAir: return "FirefighterMaydayOrLowAir";
        case ReplanTriggerReason::RiskEscalation: return "RiskEscalation";
        case ReplanTriggerReason::ManualOverride: return "ManualOverride";
    }
    return "InitialPlan";
}

enum class MissionOrderKind : std::uint8_t {
    StagingStandby = 0U,
    InteriorFireAttack = 1U,
    SearchAndRescue = 2U,
    VulnerableEvacuationAssist = 3U,
    RapidInterventionMayday = 4U,
    ContainmentIsolation = 5U,
    VentilationControl = 6U,
    TacticalWithdraw = 7U
};

[[nodiscard]] constexpr const char* to_string(MissionOrderKind k) noexcept {
    switch (k) {
        case MissionOrderKind::StagingStandby: return "StagingStandby";
        case MissionOrderKind::InteriorFireAttack: return "InteriorFireAttack";
        case MissionOrderKind::SearchAndRescue: return "SearchAndRescue";
        case MissionOrderKind::VulnerableEvacuationAssist: return "VulnerableEvacuationAssist";
        case MissionOrderKind::RapidInterventionMayday: return "RapidInterventionMayday";
        case MissionOrderKind::ContainmentIsolation: return "ContainmentIsolation";
        case MissionOrderKind::VentilationControl: return "VentilationControl";
        case MissionOrderKind::TacticalWithdraw: return "TacticalWithdraw";
    }
    return "StagingStandby";
}

enum class MissionOrderStatus : std::uint8_t {
    Proposed = 0U,
    Assigned = 1U,
    Replanned = 2U,
    AbortedSafetyOverride = 3U
};

[[nodiscard]] constexpr const char* to_string(MissionOrderStatus st) noexcept {
    switch (st) {
        case MissionOrderStatus::Proposed: return "Proposed";
        case MissionOrderStatus::Assigned: return "Assigned";
        case MissionOrderStatus::Replanned: return "Replanned";
        case MissionOrderStatus::AbortedSafetyOverride: return "AbortedSafetyOverride";
    }
    return "Proposed";
}

struct DecisionGraphNode {
    std::uint64_t node_id{0U};
    domain::ids::RoomId room_id{};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    domain::ids::ExitId exit_id{};
    DecisionNodeKind kind{DecisionNodeKind::Room};
    geometry::Point3D position{};
    std::string label{};
    bool is_exit{false};
    bool is_refuge{false};
    bool has_isolation_actuator{false};
    IsolationActuatorKind actuator_kind{IsolationActuatorKind::HvacSmokeDamper};
    std::uint64_t infra_id{0U};

    [[nodiscard]] bool operator==(const DecisionGraphNode& other) const noexcept;
};

struct DecisionGraphEdge {
    std::uint64_t edge_id{0U};
    std::uint64_t from_node{0U};
    std::uint64_t to_node{0U};
    std::uint64_t via_infra_id{0U};
    DecisionEdgeKind kind{DecisionEdgeKind::CorridorLink};
    double distance_m{5.0};
    double clear_width_m{1.2};
    bool bidirectional{true};
    bool stair_transition{false};
    bool fire_door_rated{false};
    bool manual_blocked{false};
    std::string block_reason{};

    [[nodiscard]] bool operator==(const DecisionGraphEdge& other) const noexcept;
};

struct RouteStep {
    std::uint64_t node_id{0U};
    domain::ids::RoomId room_id{};
    std::uint64_t edge_id{0U};
    double distance_m{0.0};
    double exposure_risk{0.0};
    double predicted_fire_arrival_s{1e9};

    [[nodiscard]] bool operator==(const RouteStep& other) const noexcept;
};

struct RouteRecommendation {
    std::uint64_t route_id{0U};
    std::uint64_t source_node_id{0U};
    domain::ids::RoomId source_room_id{};
    std::uint64_t target_node_id{0U};
    domain::ids::ExitId target_exit_id{};
    RouteProfile profile{RouteProfile::SafestMinHazard};
    RouteEvaluationStatus status{RouteEvaluationStatus::NoRouteAvailable};
    bool passable{false};
    std::vector<std::uint64_t> waypoint_nodes{};
    std::vector<domain::ids::RoomId> waypoint_rooms{};
    std::vector<RouteStep> steps{};
    double total_distance_m{0.0};
    double estimated_travel_time_s{0.0};
    double max_segment_hazard{0.0};
    double cumulative_exposure_risk{0.0};
    double min_fire_margin_s{1e9};
    std::string rationale{};

    RouteRecommendation() = default;
    RouteRecommendation(const RouteRecommendation& other);
    RouteRecommendation(RouteRecommendation&& other) noexcept = default;
    RouteRecommendation& operator=(const RouteRecommendation& other);
    RouteRecommendation& operator=(RouteRecommendation&& other) noexcept = default;
    ~RouteRecommendation() = default;

    [[nodiscard]] bool operator==(const RouteRecommendation& other) const noexcept;
};

struct BlockedRouteReport {
    std::uint64_t edge_id{0U};
    std::uint64_t from_node{0U};
    std::uint64_t to_node{0U};
    domain::ids::RoomId from_room_id{};
    domain::ids::RoomId to_room_id{};
    std::uint64_t via_infra_id{0U};
    RouteBlockCause block_cause{RouteBlockCause::None};
    double hazard_score{0.0};
    std::optional<double> predicted_fire_arrival_s{};
    bool reopen_unlikely{false};
    std::string summary{};

    [[nodiscard]] bool operator==(const BlockedRouteReport& other) const noexcept;
};

struct EvacuationPlanItem {
    domain::ids::RoomId room_id{};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    std::uint32_t occupant_count{0U};
    std::uint32_t vulnerable_count{0U};
    std::uint32_t trapped_count{0U};
    domain::ids::ExitId recommended_exit_id{};
    RouteRecommendation best_route{};
    RouteRecommendation safe_route{};
    bool requires_assisted_rescue{false};
    double urgency_score{0.0};
    std::string directive_text{};

    EvacuationPlanItem() = default;
    EvacuationPlanItem(const EvacuationPlanItem& other);
    EvacuationPlanItem(EvacuationPlanItem&& other) noexcept = default;
    EvacuationPlanItem& operator=(const EvacuationPlanItem& other);
    EvacuationPlanItem& operator=(EvacuationPlanItem&& other) noexcept = default;
    ~EvacuationPlanItem() = default;

    [[nodiscard]] bool operator==(const EvacuationPlanItem& other) const noexcept;
};

struct IsolationDirective {
    std::uint64_t directive_id{0U};
    IsolationActuatorKind actuator_kind{IsolationActuatorKind::FireDoor};
    domain::ids::RoomId target_room_id{};
    domain::ids::ZoneId target_zone_id{};
    std::uint64_t target_infra_id{0U};
    std::uint64_t edge_id{0U};
    bool isolate_now{true};
    TacticalPriorityTier priority{TacticalPriorityTier::Urgent};
    double expected_spread_reduction{0.0};
    std::string reason{};

    [[nodiscard]] bool operator==(const IsolationDirective& other) const noexcept;
};

struct ReplanEvent {
    std::uint64_t replan_sequence{0U};
    time::Timestamp triggered_at{};
    ReplanTriggerReason reason{ReplanTriggerReason::InitialPlan};
    std::uint64_t previous_plan_revision{0U};
    std::uint64_t new_plan_revision{0U};
    std::vector<domain::ids::RoomId> affected_rooms{};
    std::vector<domain::ids::FirefighterId> affected_firefighters{};
    std::string summary{};

    ReplanEvent() = default;
    ReplanEvent(const ReplanEvent& other);
    ReplanEvent(ReplanEvent&& other) noexcept = default;
    ReplanEvent& operator=(const ReplanEvent& other);
    ReplanEvent& operator=(ReplanEvent&& other) noexcept = default;
    ~ReplanEvent() = default;

    [[nodiscard]] bool operator==(const ReplanEvent& other) const noexcept;
};

struct DecisionMissionAssignment {
    std::uint64_t mission_id{0U};
    domain::ids::FirefighterId firefighter_id{};
    std::string callsign{};
    MissionOrderKind kind{MissionOrderKind::StagingStandby};
    MissionOrderStatus status{MissionOrderStatus::Proposed};
    TacticalPriorityTier priority{TacticalPriorityTier::Routine};
    domain::ids::RoomId target_room_id{};
    domain::ids::ExitId target_exit_id{};
    RouteRecommendation assigned_route{};
    RouteRecommendation withdrawal_route{};
    double estimated_scba_margin_s{0.0};
    bool replanned{false};
    std::string rationale{};

    DecisionMissionAssignment() = default;
    DecisionMissionAssignment(const DecisionMissionAssignment& other);
    DecisionMissionAssignment(DecisionMissionAssignment&& other) noexcept = default;
    DecisionMissionAssignment& operator=(const DecisionMissionAssignment& other);
    DecisionMissionAssignment& operator=(DecisionMissionAssignment&& other) noexcept = default;
    ~DecisionMissionAssignment() = default;

    [[nodiscard]] bool operator==(const DecisionMissionAssignment& other) const noexcept;
};

struct BuildingDecisionPlan final : public serialization::Serializable {
    domain::ids::BuildingId building_id{};
    time::Timestamp generated_at{};
    std::uint64_t plan_sequence{0U};
    std::uint64_t plan_revision{1U};
    ThreatLevel overall_threat{ThreatLevel::None};
    bool replan_triggered{false};
    std::vector<ReplanTriggerReason> replan_reasons{};

    std::vector<RouteRecommendation> best_routes{};
    std::vector<RouteRecommendation> safe_routes{};
    std::vector<BlockedRouteReport> blocked_routes{};
    std::vector<EvacuationPlanItem> evacuation_plan{};
    std::vector<IsolationDirective> isolation_directives{};
    std::vector<ResourceAllocationItem> resource_allocations{};
    std::vector<ResourceRequirement> unmet_shortfalls{};
    std::vector<DecisionMissionAssignment> mission_assignments{};
    std::vector<ReplanEvent> replan_history{};
    std::string summary{};

    BuildingDecisionPlan() = default;
    BuildingDecisionPlan(const BuildingDecisionPlan& other);
    BuildingDecisionPlan(BuildingDecisionPlan&& other) noexcept = default;
    BuildingDecisionPlan& operator=(const BuildingDecisionPlan& other);
    BuildingDecisionPlan& operator=(BuildingDecisionPlan&& other) noexcept = default;
    ~BuildingDecisionPlan() override = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kAiDecisionContractVersion;
    }

    [[nodiscard]] const RouteRecommendation* find_safe_route(
        domain::ids::RoomId source_room_id) const noexcept;
    [[nodiscard]] const DecisionMissionAssignment* find_mission_for(
        domain::ids::FirefighterId firefighter_id) const noexcept;
    [[nodiscard]] bool operator==(const BuildingDecisionPlan& other) const noexcept;
};

struct AiDecisionEngineConfig {
    double occupant_speed_mps{1.25};
    double firefighter_speed_mps{1.60};
    double stair_time_penalty_factor{1.65};
    double safe_route_hazard_weight{18.0};
    double best_route_hazard_weight{1.25};
    double tactical_route_hazard_weight{4.5};
    double block_collapse_threshold{0.70};
    double block_explosion_threshold{0.65};
    double occupant_block_hazard_threshold{0.68};
    double firefighter_block_hazard_threshold{0.88};
    double fire_arrival_safety_margin_s{20.0};
    double isolation_smoke_threshold{0.35};
    double isolation_heat_threshold{0.40};
    double min_scba_withdrawal_margin_s{180.0};
    std::size_t max_replan_history{64U};
};

struct AiDecisionEngineMetrics {
    std::uint64_t plans_generated{0U};
    std::uint64_t routes_computed{0U};
    std::uint64_t blocked_edges_detected{0U};
    std::uint64_t isolation_directives_issued{0U};
    std::uint64_t missions_assigned{0U};
    std::uint64_t replans_triggered{0U};
    std::uint64_t sinks_notified{0U};
    std::uint64_t min_latency_ns{0U};
    std::uint64_t max_latency_ns{0U};
    std::uint64_t total_latency_ns{0U};

    [[nodiscard]] double average_latency_ns() const noexcept {
        if (plans_generated == 0U) {
            return 0.0;
        }
        return static_cast<double>(total_latency_ns) / static_cast<double>(plans_generated);
    }
};

class IAiDecisionSink {
public:
    virtual ~IAiDecisionSink() = default;
    [[nodiscard]] virtual std::string sink_name() const = 0;
    [[nodiscard]] virtual core::Status on_decision_plan_updated(
        const BuildingDecisionPlan& plan) = 0;
};

class AiDecisionBinaryCodec final {
public:
    [[nodiscard]] static std::vector<std::uint8_t> serialize_plan(
        const BuildingDecisionPlan& plan);
    [[nodiscard]] static core::Result<BuildingDecisionPlan> deserialize_plan(
        const std::vector<std::uint8_t>& bytes);
    [[nodiscard]] static std::string to_json(const BuildingDecisionPlan& plan);
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_AI_DECISION_TYPES_HPP
