#ifndef FIREVISION_SENSORS_AI_RISK_TYPES_HPP
#define FIREVISION_SENSORS_AI_RISK_TYPES_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/sensors/fire_prediction_types.hpp"
#include "firevision/sensors/hazard_engine_types.hpp"
#include "firevision/sensors/occupancy_types.hpp"
#include "firevision/sensors/sensor_fusion_types.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/time/time.hpp"

namespace firevision::sensors {

inline constexpr std::uint32_t kAiRiskEngineMagic = 0x46565241U; // "FVRA"
inline constexpr serialization::ContractVersion kAiRiskEngineContractVersion{1U, 0U, 0U};

enum class ThreatLevel : std::uint8_t {
    None = 0U,
    Low = 1U,
    Moderate = 2U,
    High = 3U,
    Severe = 4U,
    Extreme = 5U
};

[[nodiscard]] constexpr const char* to_string(ThreatLevel tl) noexcept {
    switch (tl) {
        case ThreatLevel::None: return "None";
        case ThreatLevel::Low: return "Low";
        case ThreatLevel::Moderate: return "Moderate";
        case ThreatLevel::High: return "High";
        case ThreatLevel::Severe: return "Severe";
        case ThreatLevel::Extreme: return "Extreme";
    }
    return "None";
}

enum class IncidentSeverityClass : std::uint8_t {
    Minor = 0U,
    Localized = 1U,
    Escalating = 2U,
    MajorEmergency = 3U,
    Catastrophic = 4U
};

[[nodiscard]] constexpr const char* to_string(IncidentSeverityClass s) noexcept {
    switch (s) {
        case IncidentSeverityClass::Minor: return "Minor";
        case IncidentSeverityClass::Localized: return "Localized";
        case IncidentSeverityClass::Escalating: return "Escalating";
        case IncidentSeverityClass::MajorEmergency: return "MajorEmergency";
        case IncidentSeverityClass::Catastrophic: return "Catastrophic";
    }
    return "Minor";
}

enum class TacticalPriorityTier : std::uint8_t {
    Routine = 0U,
    Monitor = 1U,
    Urgent = 2U,
    Immediate = 3U,
    CriticalLifeSafety = 4U
};

[[nodiscard]] constexpr const char* to_string(TacticalPriorityTier p) noexcept {
    switch (p) {
        case TacticalPriorityTier::Routine: return "Routine";
        case TacticalPriorityTier::Monitor: return "Monitor";
        case TacticalPriorityTier::Urgent: return "Urgent";
        case TacticalPriorityTier::Immediate: return "Immediate";
        case TacticalPriorityTier::CriticalLifeSafety: return "CriticalLifeSafety";
    }
    return "Routine";
}

enum class RecommendedActionKind : std::uint8_t {
    ContinueMonitoring = 0U,
    InspectSensorConflict = 1U,
    IsolateElectricalAndUtilities = 2U,
    SuppressFireAndCloseFireDoors = 3U,
    VentilateSmokeZone = 4U,
    AssistVulnerableEvacuation = 5U,
    ExecuteMassEvacuation = 6U,
    DeploySearchAndRescue = 7U,
    EstablishCollapsePerimeter = 8U,
    HazardousExplosionStandBack = 9U,
    MedicalTriageAndExtract = 10U
};

[[nodiscard]] constexpr const char* to_string(RecommendedActionKind a) noexcept {
    switch (a) {
        case RecommendedActionKind::ContinueMonitoring: return "ContinueMonitoring";
        case RecommendedActionKind::InspectSensorConflict: return "InspectSensorConflict";
        case RecommendedActionKind::IsolateElectricalAndUtilities:
            return "IsolateElectricalAndUtilities";
        case RecommendedActionKind::SuppressFireAndCloseFireDoors:
            return "SuppressFireAndCloseFireDoors";
        case RecommendedActionKind::VentilateSmokeZone: return "VentilateSmokeZone";
        case RecommendedActionKind::AssistVulnerableEvacuation:
            return "AssistVulnerableEvacuation";
        case RecommendedActionKind::ExecuteMassEvacuation: return "ExecuteMassEvacuation";
        case RecommendedActionKind::DeploySearchAndRescue: return "DeploySearchAndRescue";
        case RecommendedActionKind::EstablishCollapsePerimeter: return "EstablishCollapsePerimeter";
        case RecommendedActionKind::HazardousExplosionStandBack:
            return "HazardousExplosionStandBack";
        case RecommendedActionKind::MedicalTriageAndExtract: return "MedicalTriageAndExtract";
    }
    return "ContinueMonitoring";
}

enum class EmergencyResourceKind : std::uint8_t {
    FireEngineCrew = 0U,
    LadderTruckTeam = 1U,
    SearchAndRescueSquad = 2U,
    MedicalEMTUnit = 3U,
    HazmatUnit = 4U,
    CommandPostUnit = 5U,
    UtilityIsolationTech = 6U,
    DroneReconUnit = 7U
};

[[nodiscard]] constexpr const char* to_string(EmergencyResourceKind k) noexcept {
    switch (k) {
        case EmergencyResourceKind::FireEngineCrew: return "FireEngineCrew";
        case EmergencyResourceKind::LadderTruckTeam: return "LadderTruckTeam";
        case EmergencyResourceKind::SearchAndRescueSquad: return "SearchAndRescueSquad";
        case EmergencyResourceKind::MedicalEMTUnit: return "MedicalEMTUnit";
        case EmergencyResourceKind::HazmatUnit: return "HazmatUnit";
        case EmergencyResourceKind::CommandPostUnit: return "CommandPostUnit";
        case EmergencyResourceKind::UtilityIsolationTech: return "UtilityIsolationTech";
        case EmergencyResourceKind::DroneReconUnit: return "DroneReconUnit";
    }
    return "FireEngineCrew";
}

struct ResourceRequirement {
    EmergencyResourceKind kind{EmergencyResourceKind::FireEngineCrew};
    std::uint32_t units_needed{0U};
    domain::ids::FloorId target_floor_id{};
    domain::ids::ZoneId target_zone_id{};
    domain::ids::RoomId target_room_id{};
    TacticalPriorityTier priority{TacticalPriorityTier::Routine};
    std::string rationale{};

    [[nodiscard]] bool operator==(const ResourceRequirement& other) const noexcept;
};

struct ResourceAllocationItem {
    std::uint64_t allocation_id{0U};
    EmergencyResourceKind resource_kind{EmergencyResourceKind::FireEngineCrew};
    std::string assigned_unit_label{};
    domain::ids::FloorId target_floor_id{};
    domain::ids::ZoneId target_zone_id{};
    domain::ids::RoomId target_room_id{};
    std::uint32_t units_allocated{0U};
    TacticalPriorityTier priority{TacticalPriorityTier::Routine};
    std::string mission_summary{};

    [[nodiscard]] bool operator==(const ResourceAllocationItem& other) const noexcept;
};

struct AvailableResourcePool {
    std::uint32_t fire_engine_crews{4U};
    std::uint32_t ladder_teams{2U};
    std::uint32_t rescue_squads{3U};
    std::uint32_t medical_emt_units{3U};
    std::uint32_t hazmat_units{1U};
    std::uint32_t command_post_units{1U};
    std::uint32_t utility_techs{2U};
    std::uint32_t drone_units{2U};

    [[nodiscard]] bool operator==(const AvailableResourcePool& other) const noexcept;
};

struct MedicalRiskAssessment {
    double overall_medical_risk{0.0};
    double thermal_burn_risk{0.0};
    double smoke_inhalation_risk{0.0};
    double co_poisoning_risk{0.0};
    double crush_trauma_risk{0.0};
    std::uint32_t estimated_people_at_risk{0U};
    std::uint32_t vulnerable_people_at_risk{0U};
    std::string triage_level{"NONE"};
    std::string clinical_summary{};

    [[nodiscard]] bool operator==(const MedicalRiskAssessment& other) const noexcept;
};

struct CommandSuggestion {
    std::uint64_t suggestion_id{0U};
    std::string target_role{};
    RecommendedActionKind action{RecommendedActionKind::ContinueMonitoring};
    TacticalPriorityTier priority{TacticalPriorityTier::Routine};
    double confidence{1.0};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    domain::ids::RoomId room_id{};
    double urgency_window_s{300.0};
    std::string command_text{};
    std::string reasoning{};

    [[nodiscard]] bool operator==(const CommandSuggestion& other) const noexcept;
};

struct RoomRiskAssessment {
    domain::ids::BuildingId building_id{};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    domain::ids::RoomId room_id{};
    std::string label{};
    IncidentSeverityClass severity{IncidentSeverityClass::Minor};
    TacticalPriorityTier priority{TacticalPriorityTier::Routine};
    ThreatLevel threat_level{ThreatLevel::None};
    double risk_score{0.0};
    double escalation_factor{0.0};
    double confidence{1.0};
    MedicalRiskAssessment medical_risk{};
    RecommendedActionKind recommended_action{RecommendedActionKind::ContinueMonitoring};
    std::vector<ResourceRequirement> required_resources{};
    std::string rationale{};

    RoomRiskAssessment() = default;
    RoomRiskAssessment(const RoomRiskAssessment& other);
    RoomRiskAssessment(RoomRiskAssessment&& other) noexcept = default;
    RoomRiskAssessment& operator=(const RoomRiskAssessment& other);
    RoomRiskAssessment& operator=(RoomRiskAssessment&& other) noexcept = default;
    ~RoomRiskAssessment() = default;

    [[nodiscard]] bool operator==(const RoomRiskAssessment& other) const noexcept;
};

struct BuildingRiskAssessment final : public serialization::Serializable {
    domain::ids::BuildingId building_id{};
    time::Timestamp assessed_at{};
    std::uint64_t assessment_sequence{0U};
    IncidentSeverityClass severity{IncidentSeverityClass::Minor};
    TacticalPriorityTier priority{TacticalPriorityTier::Routine};
    ThreatLevel threat_level{ThreatLevel::None};
    double overall_risk_score{0.0};
    double overall_medical_risk{0.0};
    double confidence{1.0};
    std::uint32_t total_people_at_risk{0U};
    std::uint32_t vulnerable_people_at_risk{0U};
    RecommendedActionKind primary_action{RecommendedActionKind::ContinueMonitoring};

    std::vector<RoomRiskAssessment> room_risks{};
    std::vector<ResourceRequirement> required_resources{};
    std::vector<ResourceAllocationItem> resource_allocations{};
    std::vector<ResourceRequirement> unmet_resource_shortfalls{};
    std::vector<CommandSuggestion> command_suggestions{};
    std::string medical_summary{};
    std::string summary{};

    BuildingRiskAssessment() = default;
    BuildingRiskAssessment(const BuildingRiskAssessment& other);
    BuildingRiskAssessment(BuildingRiskAssessment&& other) noexcept = default;
    BuildingRiskAssessment& operator=(const BuildingRiskAssessment& other);
    BuildingRiskAssessment& operator=(BuildingRiskAssessment&& other) noexcept = default;
    ~BuildingRiskAssessment() override = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kAiRiskEngineContractVersion;
    }

    [[nodiscard]] const RoomRiskAssessment* find_room(
        domain::ids::RoomId room_id) const noexcept;
    [[nodiscard]] bool operator==(const BuildingRiskAssessment& other) const noexcept;
};

struct AiRiskEngineConfig {
    AvailableResourcePool available_resources{};
    double high_threat_threshold{0.55};
    double severe_threat_threshold{0.75};
    double extreme_threat_threshold{0.90};
    double escalation_lookahead_weight{0.30};
    bool request_mutual_aid_on_shortfall{true};
    std::size_t max_rooms{16384U};
};

struct AiRiskEngineMetrics {
    std::uint64_t assessments_computed{0U};
    std::uint64_t room_risks_inferred{0U};
    std::uint64_t commands_generated{0U};
    std::uint64_t mutual_aid_shortfalls{0U};
    std::uint64_t sinks_notified{0U};
    std::uint64_t min_latency_ns{0U};
    std::uint64_t max_latency_ns{0U};
    std::uint64_t total_latency_ns{0U};

    [[nodiscard]] double average_latency_ns() const noexcept {
        if (assessments_computed == 0U) {
            return 0.0;
        }
        return static_cast<double>(total_latency_ns) /
               static_cast<double>(assessments_computed);
    }
};

class IAiRiskAssessmentSink {
public:
    virtual ~IAiRiskAssessmentSink() = default;
    [[nodiscard]] virtual std::string sink_name() const = 0;
    [[nodiscard]] virtual core::Status on_risk_assessed(
        const BuildingRiskAssessment& assessment) = 0;
};

class AiRiskBinaryCodec final {
public:
    [[nodiscard]] static std::vector<std::uint8_t> serialize_assessment(
        const BuildingRiskAssessment& assessment);
    [[nodiscard]] static core::Result<BuildingRiskAssessment> deserialize_assessment(
        const std::vector<std::uint8_t>& bytes);
    [[nodiscard]] static std::string to_json(const BuildingRiskAssessment& assessment);
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_AI_RISK_TYPES_HPP
