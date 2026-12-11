#ifndef FIREVISION_SENSORS_SENSOR_FUSION_TYPES_HPP
#define FIREVISION_SENSORS_SENSOR_FUSION_TYPES_HPP

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/events/event_bus.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/sensors/sensor_event_types.hpp"
#include "firevision/sensors/sensor_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::sensors {

inline constexpr std::uint32_t kFusionContractMagic = 0x46565346U; // "FVSF"
inline constexpr serialization::ContractVersion kFusionContractVersion{1U, 0U, 0U};

enum class FusionHypothesisKind : std::uint8_t {
    FireIgnition = 0U,
    SmokeSpread = 1U,
    EvacuationNeed = 2U,
    OccupancyPresence = 3U,
    StructuralThermalRisk = 4U
};

inline constexpr std::size_t kFusionHypothesisCount = 5U;

[[nodiscard]] constexpr const char* to_string(FusionHypothesisKind kind) noexcept {
    switch (kind) {
        case FusionHypothesisKind::FireIgnition: return "FireIgnition";
        case FusionHypothesisKind::SmokeSpread: return "SmokeSpread";
        case FusionHypothesisKind::EvacuationNeed: return "EvacuationNeed";
        case FusionHypothesisKind::OccupancyPresence: return "OccupancyPresence";
        case FusionHypothesisKind::StructuralThermalRisk: return "StructuralThermalRisk";
    }
    return "FireIgnition";
}

enum class FusionQualityLevel : std::uint8_t {
    Unknown = 0U,
    High = 1U,
    Medium = 2U,
    Low = 3U,
    Uncertain = 4U,
    InsufficientEvidence = 5U
};

[[nodiscard]] constexpr const char* to_string(FusionQualityLevel level) noexcept {
    switch (level) {
        case FusionQualityLevel::Unknown: return "Unknown";
        case FusionQualityLevel::High: return "High";
        case FusionQualityLevel::Medium: return "Medium";
        case FusionQualityLevel::Low: return "Low";
        case FusionQualityLevel::Uncertain: return "Uncertain";
        case FusionQualityLevel::InsufficientEvidence: return "InsufficientEvidence";
    }
    return "Unknown";
}

enum class ConflictResolutionStrategy : std::uint8_t {
    ReliabilityWeightedBayesian = 0U,
    DempsterShaferBelief = 1U,
    ConservativeSafetyMax = 2U,
    MedianConsensus = 3U
};

[[nodiscard]] constexpr const char* to_string(ConflictResolutionStrategy s) noexcept {
    switch (s) {
        case ConflictResolutionStrategy::ReliabilityWeightedBayesian:
            return "ReliabilityWeightedBayesian";
        case ConflictResolutionStrategy::DempsterShaferBelief:
            return "DempsterShaferBelief";
        case ConflictResolutionStrategy::ConservativeSafetyMax:
            return "ConservativeSafetyMax";
        case ConflictResolutionStrategy::MedianConsensus:
            return "MedianConsensus";
    }
    return "ReliabilityWeightedBayesian";
}

enum class MissingDataPolicy : std::uint8_t {
    PriorFallback = 0U,
    DecayedLastKnown = 1U,
    RequireMinimumModalities = 2U
};

enum class FalseAlarmReason : std::uint8_t {
    None = 0U,
    SingleSensorSpikeWithoutCorroboration = 1U,
    OutOfRangeOrFaulted = 2U,
    TransientBurstCleared = 3U,
    UnconfirmedManualTest = 4U,
    SteamOrHumidityInterference = 5U,
    StaleOnlyEvidence = 6U
};

[[nodiscard]] constexpr const char* to_string(FalseAlarmReason r) noexcept {
    switch (r) {
        case FalseAlarmReason::None: return "None";
        case FalseAlarmReason::SingleSensorSpikeWithoutCorroboration:
            return "SingleSensorSpikeWithoutCorroboration";
        case FalseAlarmReason::OutOfRangeOrFaulted: return "OutOfRangeOrFaulted";
        case FalseAlarmReason::TransientBurstCleared: return "TransientBurstCleared";
        case FalseAlarmReason::UnconfirmedManualTest: return "UnconfirmedManualTest";
        case FalseAlarmReason::SteamOrHumidityInterference:
            return "SteamOrHumidityInterference";
        case FalseAlarmReason::StaleOnlyEvidence: return "StaleOnlyEvidence";
    }
    return "None";
}

struct FusionScopeKey {
    domain::ids::BuildingId building_id{};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    domain::ids::RoomId room_id{};

    [[nodiscard]] bool operator==(const FusionScopeKey& other) const noexcept;
    [[nodiscard]] bool operator<(const FusionScopeKey& other) const noexcept;
    [[nodiscard]] std::string to_string() const;
};

struct SensorEvidenceObservation {
    domain::ids::SensorId sensor_id{};
    UniversalSensorType sensor_type{UniversalSensorType::Unspecified};
    SensorBuildingMapping mapping{};
    SensorLocation location{};
    SensorPayloadKind payload_kind{SensorPayloadKind::Unspecified};
    double calibrated_value{0.0};
    bool binary_state{false};
    std::int64_t integer_count{0};
    std::uint32_t target_count{0U};
    double normalized_activation{0.0};
    double sensor_confidence{0.0};
    SensorHealth health{SensorHealth::Unknown};
    SensorDataQuality quality{SensorDataQuality::Unknown};
    SensorOperationalStatus status{SensorOperationalStatus::Active};
    bool calibration_valid{true};
    bool simulated{false};
    std::uint64_t sequence{0U};
    time::Timestamp event_time{};
    time::Timestamp receive_time{};

    [[nodiscard]] bool operator==(const SensorEvidenceObservation& other) const noexcept;
};

struct FusedSourceAttribution {
    domain::ids::SensorId sensor_id{};
    UniversalSensorType sensor_type{UniversalSensorType::Unspecified};
    double weight{0.0};
    double evidence_probability{0.0};
    double reliability{0.0};
    double disagreement_score{0.0};
    bool is_stale{false};
    bool is_outlier{false};
    SensorHealth health{SensorHealth::Unknown};
    SensorDataQuality quality{SensorDataQuality::Unknown};
    time::Timestamp last_sample_at{};
    std::string note{};

    [[nodiscard]] bool operator==(const FusedSourceAttribution& other) const noexcept;
};

struct ConflictDiagnostics {
    bool has_conflict{false};
    double conflict_score{0.0};
    double shannon_entropy{0.0};
    std::vector<domain::ids::SensorId> disagreeing_sensor_ids{};
    std::vector<domain::ids::SensorId> outlier_sensor_ids{};
    ConflictResolutionStrategy strategy_used{
        ConflictResolutionStrategy::ReliabilityWeightedBayesian};
    std::string summary{};

    ConflictDiagnostics() = default;
    ConflictDiagnostics(const ConflictDiagnostics& other);
    ConflictDiagnostics(ConflictDiagnostics&& other) noexcept = default;
    ConflictDiagnostics& operator=(const ConflictDiagnostics& other);
    ConflictDiagnostics& operator=(ConflictDiagnostics&& other) noexcept = default;
    ~ConflictDiagnostics() = default;

    [[nodiscard]] bool operator==(const ConflictDiagnostics& other) const noexcept;
};

struct FalseAlarmAssessment {
    bool likely_false_alarm{false};
    double false_alarm_probability{0.0};
    FalseAlarmReason reason{FalseAlarmReason::None};
    std::size_t corroborating_modalities{0U};
    std::string summary{};

    [[nodiscard]] bool operator==(const FalseAlarmAssessment& other) const noexcept;
};

struct MissingDataDiagnostics {
    std::vector<UniversalSensorType> expected_modalities{};
    std::vector<UniversalSensorType> observed_modalities{};
    std::vector<UniversalSensorType> missing_modalities{};
    std::size_t stale_sensor_count{0U};
    std::size_t faulted_sensor_count{0U};
    double missing_ratio{0.0};
    bool degraded_mode{false};

    MissingDataDiagnostics() = default;
    MissingDataDiagnostics(const MissingDataDiagnostics& other);
    MissingDataDiagnostics(MissingDataDiagnostics&& other) noexcept = default;
    MissingDataDiagnostics& operator=(const MissingDataDiagnostics& other);
    MissingDataDiagnostics& operator=(MissingDataDiagnostics&& other) noexcept = default;
    ~MissingDataDiagnostics() = default;

    [[nodiscard]] bool operator==(const MissingDataDiagnostics& other) const noexcept;
};

struct UncertaintyEstimate {
    double epistemic_uncertainty{1.0};
    double aleatoric_uncertainty{0.5};
    double total_uncertainty{1.0};
    double credible_interval_low{0.0};
    double credible_interval_high{1.0};

    [[nodiscard]] bool operator==(const UncertaintyEstimate& other) const noexcept;
};

struct FusedAssessment {
    std::uint64_t assessment_id{0U};
    FusionHypothesisKind hypothesis{FusionHypothesisKind::FireIgnition};
    FusionScopeKey scope{};
    double probability{0.0};
    double confidence{0.0};
    double reliability{0.0};
    FusionQualityLevel quality{FusionQualityLevel::Unknown};
    bool active{false};
    events::EventPriority recommended_priority{events::EventPriority::Normal};
    time::Timestamp fused_at{};
    std::vector<FusedSourceAttribution> source_attributions{};
    ConflictDiagnostics conflict{};
    FalseAlarmAssessment false_alarm{};
    MissingDataDiagnostics missing_data{};
    UncertaintyEstimate uncertainty{};
    std::string summary{};

    FusedAssessment() = default;
    FusedAssessment(const FusedAssessment& other);
    FusedAssessment(FusedAssessment&& other) noexcept = default;
    FusedAssessment& operator=(const FusedAssessment& other);
    FusedAssessment& operator=(FusedAssessment&& other) noexcept = default;
    ~FusedAssessment() = default;

    [[nodiscard]] bool operator==(const FusedAssessment& other) const noexcept;
};

struct FusionZoneSummary final : public serialization::Serializable {
    FusionScopeKey scope{};
    std::uint64_t assessment_sequence{0U};
    time::Timestamp assessed_at{};
    double fire_probability{0.0};
    double fire_confidence{0.0};
    double smoke_probability{0.0};
    double evacuation_need_probability{0.0};
    double evacuation_confidence{0.0};
    double occupancy_probability{0.0};
    double structural_risk_probability{0.0};
    double estimated_temperature_kelvin{293.15};
    double estimated_smoke_density{0.0};
    double estimated_co_ppm{0.0};
    std::uint32_t estimated_occupants{0U};
    double overall_reliability{0.0};
    UncertaintyEstimate overall_uncertainty{};
    bool any_conflict{false};
    bool any_false_alarm_suppressed{false};
    bool degraded_mode{false};
    bool any_simulated{false};
    std::vector<FusedAssessment> assessments{};
    std::string summary{};

    FusionZoneSummary() = default;
    FusionZoneSummary(const FusionZoneSummary& other);
    FusionZoneSummary(FusionZoneSummary&& other) noexcept = default;
    FusionZoneSummary& operator=(const FusionZoneSummary& other);
    FusionZoneSummary& operator=(FusionZoneSummary&& other) noexcept = default;
    ~FusionZoneSummary() override = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kFusionContractVersion;
    }

    [[nodiscard]] const FusedAssessment* find_hypothesis(
        FusionHypothesisKind kind) const noexcept;

    [[nodiscard]] bool operator==(const FusionZoneSummary& other) const noexcept;
};

struct FusionEngineConfig {
    ConflictResolutionStrategy conflict_strategy{
        ConflictResolutionStrategy::ReliabilityWeightedBayesian};
    MissingDataPolicy missing_data_policy{MissingDataPolicy::DecayedLastKnown};
    std::chrono::milliseconds stale_horizon{std::chrono::milliseconds(15000)};
    std::chrono::milliseconds decay_half_life{std::chrono::milliseconds(5000)};
    std::chrono::milliseconds corroboration_window{std::chrono::milliseconds(10000)};
    double conflict_threshold{0.32};
    double outlier_z_threshold{2.2};
    double activation_threshold{0.55};
    double single_sensor_probability_cap{0.42};
    bool allow_critical_single_source_override{true};
    std::size_t min_modalities_for_full_confidence{2U};
    double prior_fire{0.02};
    double prior_smoke{0.03};
    double prior_evacuation{0.04};
    double prior_occupancy{0.20};
    double prior_structural{0.02};
    std::size_t max_scopes{8192U};
    std::size_t max_sensors_per_scope{512U};
};

struct FusionEngineMetrics {
    std::uint64_t events_ingested{0U};
    std::uint64_t assessments_computed{0U};
    std::uint64_t sinks_notified{0U};
    std::uint64_t conflicts_detected{0U};
    std::uint64_t outliers_downweighted{0U};
    std::uint64_t false_alarms_flagged{0U};
    std::uint64_t degraded_assessments{0U};
    std::uint64_t stale_sensors_pruned{0U};
    std::size_t active_scopes{0U};
    std::size_t tracked_sensors{0U};
    std::uint64_t min_fusion_latency_ns{0U};
    std::uint64_t max_fusion_latency_ns{0U};
    std::uint64_t total_fusion_latency_ns{0U};

    [[nodiscard]] double average_fusion_latency_ns() const noexcept {
        if (assessments_computed == 0U) {
            return 0.0;
        }
        return static_cast<double>(total_fusion_latency_ns) /
               static_cast<double>(assessments_computed);
    }
};

class IFusionOutputSink {
public:
    virtual ~IFusionOutputSink() = default;
    [[nodiscard]] virtual std::string sink_name() const = 0;
    [[nodiscard]] virtual core::Status on_fusion_updated(
        const FusionZoneSummary& summary) = 0;
};

class FusionBinaryCodec final {
public:
    [[nodiscard]] static std::vector<std::uint8_t> serialize_summary(
        const FusionZoneSummary& summary);
    [[nodiscard]] static core::Result<FusionZoneSummary> deserialize_summary(
        const std::vector<std::uint8_t>& bytes);
    [[nodiscard]] static std::string to_json(const FusionZoneSummary& summary);
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_SENSOR_FUSION_TYPES_HPP
