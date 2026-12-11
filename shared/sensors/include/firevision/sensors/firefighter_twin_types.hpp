#ifndef FIREVISION_SENSORS_FIREFIGHTER_TWIN_TYPES_HPP
#define FIREVISION_SENSORS_FIREFIGHTER_TWIN_TYPES_HPP

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/sensors/occupancy_types.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/time/time.hpp"

namespace firevision::sensors {

inline constexpr std::uint32_t kFirefighterTwinMagic = 0x46564654U; // "FVFT"
inline constexpr serialization::ContractVersion kFirefighterTwinVersion{1U, 0U, 0U};

enum class FirefighterMissionStatus : std::uint8_t {
    Standby = 0U,
    Assigned = 1U,
    EnRoute = 2U,
    InteriorAttack = 3U,
    SearchAndRescue = 4U,
    Ventilation = 5U,
    Extraction = 6U,
    RITStandby = 7U,
    EmergencyMayday = 8U,
    Exiting = 9U
};

[[nodiscard]] constexpr const char* to_string(FirefighterMissionStatus st) noexcept {
    switch (st) {
        case FirefighterMissionStatus::Standby: return "Standby";
        case FirefighterMissionStatus::Assigned: return "Assigned";
        case FirefighterMissionStatus::EnRoute: return "EnRoute";
        case FirefighterMissionStatus::InteriorAttack: return "InteriorAttack";
        case FirefighterMissionStatus::SearchAndRescue: return "SearchAndRescue";
        case FirefighterMissionStatus::Ventilation: return "Ventilation";
        case FirefighterMissionStatus::Extraction: return "Extraction";
        case FirefighterMissionStatus::RITStandby: return "RITStandby";
        case FirefighterMissionStatus::EmergencyMayday: return "EmergencyMayday";
        case FirefighterMissionStatus::Exiting: return "Exiting";
    }
    return "Standby";
}

enum class FirefighterBiometricHealth : std::uint8_t {
    Nominal = 0U,
    ElevatedStrain = 1U,
    HeatStressWarning = 2U,
    MedicalAlert = 3U,
    CriticalIncapacitated = 4U,
    PassAlarmTriggered = 5U
};

[[nodiscard]] constexpr const char* to_string(FirefighterBiometricHealth h) noexcept {
    switch (h) {
        case FirefighterBiometricHealth::Nominal: return "Nominal";
        case FirefighterBiometricHealth::ElevatedStrain: return "ElevatedStrain";
        case FirefighterBiometricHealth::HeatStressWarning: return "HeatStressWarning";
        case FirefighterBiometricHealth::MedicalAlert: return "MedicalAlert";
        case FirefighterBiometricHealth::CriticalIncapacitated: return "CriticalIncapacitated";
        case FirefighterBiometricHealth::PassAlarmTriggered: return "PassAlarmTriggered";
    }
    return "Nominal";
}

enum class ThermalExposureZone : std::uint8_t {
    Ambient = 0U,
    Warm = 1U,
    ElevatedGearLoad = 2U,
    TurnoutLimitWarning = 3U,
    FlashoverCritical = 4U
};

[[nodiscard]] constexpr const char* to_string(ThermalExposureZone z) noexcept {
    switch (z) {
        case ThermalExposureZone::Ambient: return "Ambient";
        case ThermalExposureZone::Warm: return "Warm";
        case ThermalExposureZone::ElevatedGearLoad: return "ElevatedGearLoad";
        case ThermalExposureZone::TurnoutLimitWarning: return "TurnoutLimitWarning";
        case ThermalExposureZone::FlashoverCritical: return "FlashoverCritical";
    }
    return "Ambient";
}

enum class FirefighterCommsStatus : std::uint8_t {
    Online = 0U,
    Degraded = 1U,
    LostSignal = 2U,
    Mayday = 3U
};

[[nodiscard]] constexpr const char* to_string(FirefighterCommsStatus c) noexcept {
    switch (c) {
        case FirefighterCommsStatus::Online: return "Online";
        case FirefighterCommsStatus::Degraded: return "Degraded";
        case FirefighterCommsStatus::LostSignal: return "LostSignal";
        case FirefighterCommsStatus::Mayday: return "Mayday";
    }
    return "Online";
}

struct ScbaAirTankStatus {
    double cylinder_volume_l{6.8};
    double max_pressure_bar{300.0};
    double pressure_bar{300.0};
    double remaining_percent{100.0};
    double consumption_l_per_min{45.0};
    double estimated_minutes_remaining{45.3};
    bool low_air_alarm{false};
    bool vibralert_critical{false};

    [[nodiscard]] bool operator==(const ScbaAirTankStatus& other) const noexcept;
};

struct EquipmentGearItem {
    std::string item_name{};
    bool operational{true};
    double battery_or_integrity_percent{100.0};

    [[nodiscard]] bool operator==(const EquipmentGearItem& other) const noexcept;
};

struct FirefighterEquipmentLoadout {
    bool scba_unit_ok{true};
    bool pass_device_armed{true};
    bool pass_alarm_active{false};
    bool thermal_imager_ok{true};
    bool radio_transceiver_ok{true};
    bool hose_line_charged{false};
    bool forcible_entry_tool{true};
    double ppe_integrity_percent{100.0};
    std::vector<EquipmentGearItem> extra_gear{};

    FirefighterEquipmentLoadout() = default;
    FirefighterEquipmentLoadout(const FirefighterEquipmentLoadout& other);
    FirefighterEquipmentLoadout(FirefighterEquipmentLoadout&& other) noexcept = default;
    FirefighterEquipmentLoadout& operator=(const FirefighterEquipmentLoadout& other);
    FirefighterEquipmentLoadout& operator=(FirefighterEquipmentLoadout&& other) noexcept = default;
    ~FirefighterEquipmentLoadout() = default;

    [[nodiscard]] bool operator==(const FirefighterEquipmentLoadout& other) const noexcept;
};

struct FirefighterThermalState {
    double ambient_temperature_k{293.15};
    double suit_outer_temp_k{300.0};
    double core_body_temp_c{37.0};
    double heat_flux_kw_m2{0.0};
    double cumulative_heat_dose_kj_m2{0.0};
    double safe_work_minutes_remaining{30.0};
    ThermalExposureZone exposure_zone{ThermalExposureZone::Ambient};

    [[nodiscard]] bool operator==(const FirefighterThermalState& other) const noexcept;
};

struct FirefighterMissionAssignment {
    std::uint64_t mission_id{0U};
    std::string mission_type{"Standby"};
    std::string assigned_by{};
    domain::ids::FloorId target_floor_id{};
    domain::ids::ZoneId target_zone_id{};
    domain::ids::RoomId target_room_id{};
    FirefighterMissionStatus status{FirefighterMissionStatus::Standby};
    time::Timestamp assigned_at{};
    std::string objective_summary{};

    [[nodiscard]] bool operator==(const FirefighterMissionAssignment& other) const noexcept;
};

struct FirefighterCommsState {
    bool radio_connected{true};
    double signal_strength_dbm{-65.0};
    double packet_loss_rate{0.0};
    time::Timestamp last_heartbeat_at{};
    time::Timestamp last_ack_at{};
    bool mayday_active{false};
    std::int64_t telemetry_age_ms{0};
    FirefighterCommsStatus comms_status{FirefighterCommsStatus::Online};

    [[nodiscard]] bool operator==(const FirefighterCommsState& other) const noexcept;
};

struct FirefighterTelemetryInput {
    domain::ids::FirefighterId firefighter_id{};
    std::string callsign{};
    std::string squad_id{};
    domain::ids::BuildingId building_id{};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    domain::ids::RoomId room_id{};
    geometry::Point3D position{};

    double heart_rate_bpm{88.0};
    double respiratory_rate_rpm{18.0};
    double air_tank_pressure_bar{290.0};
    double cylinder_volume_l{6.8};
    double air_consumption_l_per_min{0.0}; // 0 => auto-estimate from exertion & HR
    std::optional<FirefighterEquipmentLoadout> equipment{};
    bool imu_motion_detected{true};

    std::optional<double> ambient_temperature_k{};
    double suit_outer_temp_k{302.0};
    double core_body_temp_c{37.1};
    double heat_flux_kw_m2{0.0};

    bool radio_connected{true};
    double signal_strength_dbm{-62.0};
    double packet_loss_rate{0.0};
    bool mayday_triggered{false};
    bool ack_received{false};
    time::Timestamp observed_at{};
    bool simulated{false};
};

struct FirefighterDigitalTwinState {
    domain::ids::FirefighterId firefighter_id{};
    std::string callsign{};
    std::string squad_id{};

    // Location
    domain::ids::BuildingId building_id{};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    domain::ids::RoomId room_id{};
    geometry::Point3D position{};

    // Heart Rate & Health
    double heart_rate_bpm{80.0};
    double peak_heart_rate_bpm{80.0};
    double respiratory_rate_rpm{16.0};
    FirefighterBiometricHealth health{FirefighterBiometricHealth::Nominal};
    double biometric_fatigue_score{0.0};

    // Air Tank, Equipment, Thermal State, Mission, Movement, Communication, Live Tracking
    ScbaAirTankStatus air_tank{};
    FirefighterEquipmentLoadout equipment{};
    FirefighterThermalState thermal{};
    FirefighterMissionAssignment mission{};

    Velocity3D velocity{};
    double speed_m_per_s{0.0};
    double heading_deg{0.0};
    double distance_traveled_m{0.0};
    MovementState movement_state{MovementState::Stationary};
    double stationary_duration_s{0.0};

    FirefighterCommsState comms{};

    std::vector<TrackedTrajectorySample> breadcrumb_history{};
    std::optional<double> predicted_exit_eta_s{};
    bool recall_recommended{false};
    bool needs_rescue_rit{false};
    double safety_score{1.0};
    time::Timestamp first_seen_at{};
    time::Timestamp last_seen_at{};
    bool simulated{false};
    std::vector<std::string> alerts{};

    FirefighterDigitalTwinState() = default;
    FirefighterDigitalTwinState(const FirefighterDigitalTwinState& other);
    FirefighterDigitalTwinState(FirefighterDigitalTwinState&& other) noexcept = default;
    FirefighterDigitalTwinState& operator=(const FirefighterDigitalTwinState& other);
    FirefighterDigitalTwinState& operator=(FirefighterDigitalTwinState&& other) noexcept = default;
    ~FirefighterDigitalTwinState() = default;

    [[nodiscard]] bool operator==(const FirefighterDigitalTwinState& other) const noexcept;
};

struct SquadDigitalTwinSnapshot final : public serialization::Serializable {
    domain::ids::BuildingId building_id{};
    time::Timestamp captured_at{};
    std::uint64_t snapshot_sequence{0U};
    std::size_t total_firefighters{0U};
    std::size_t interior_active_count{0U};
    std::size_t recall_recommended_count{0U};
    std::size_t mayday_or_rit_count{0U};
    double min_air_minutes_remaining{100.0};
    double min_safety_score{1.0};
    std::vector<FirefighterDigitalTwinState> firefighters{};
    std::string summary{};

    SquadDigitalTwinSnapshot() = default;
    SquadDigitalTwinSnapshot(const SquadDigitalTwinSnapshot& other);
    SquadDigitalTwinSnapshot(SquadDigitalTwinSnapshot&& other) noexcept = default;
    SquadDigitalTwinSnapshot& operator=(const SquadDigitalTwinSnapshot& other);
    SquadDigitalTwinSnapshot& operator=(SquadDigitalTwinSnapshot&& other) noexcept = default;
    ~SquadDigitalTwinSnapshot() override = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kFirefighterTwinVersion;
    }

    [[nodiscard]] const FirefighterDigitalTwinState* find_firefighter(
        domain::ids::FirefighterId id) const noexcept;
    [[nodiscard]] bool operator==(const SquadDigitalTwinSnapshot& other) const noexcept;
};

struct FirefighterTwinConfig {
    double max_normal_heart_rate_bpm{165.0};
    double critical_heart_rate_bpm{188.0};
    double critical_core_temp_c{39.2};
    double low_air_percent_threshold{25.0};
    double critical_air_percent_threshold{12.0};
    double low_air_minutes_threshold{8.0};
    double pass_inactivity_seconds{25.0};
    std::chrono::milliseconds comms_degraded_timeout{std::chrono::milliseconds(6000)};
    std::chrono::milliseconds comms_lost_timeout{std::chrono::milliseconds(15000)};
    double burnout_suit_temp_threshold_k{450.0};
    double critical_suit_temp_threshold_k{573.15};
    std::size_t max_breadcrumbs{64U};
    std::size_t max_firefighters{2048U};
};

struct FirefighterTwinMetrics {
    std::uint64_t telemetry_packets_ingested{0U};
    std::uint64_t alerts_raised{0U};
    std::uint64_t maydays_triggered{0U};
    std::uint64_t pass_alarms_triggered{0U};
    std::uint64_t comms_dropouts_detected{0U};
    std::uint64_t sinks_notified{0U};
    std::size_t active_firefighters{0U};
    std::uint64_t min_latency_ns{0U};
    std::uint64_t max_latency_ns{0U};
    std::uint64_t total_latency_ns{0U};

    [[nodiscard]] double average_latency_ns() const noexcept {
        if (telemetry_packets_ingested == 0U) {
            return 0.0;
        }
        return static_cast<double>(total_latency_ns) /
               static_cast<double>(telemetry_packets_ingested);
    }
};

class IFirefighterTwinSink {
public:
    virtual ~IFirefighterTwinSink() = default;
    [[nodiscard]] virtual std::string sink_name() const = 0;
    [[nodiscard]] virtual core::Status on_firefighter_twin_updated(
        const SquadDigitalTwinSnapshot& snapshot) = 0;
};

class FirefighterTwinBinaryCodec final {
public:
    [[nodiscard]] static std::vector<std::uint8_t> serialize_snapshot(
        const SquadDigitalTwinSnapshot& snapshot);
    [[nodiscard]] static core::Result<SquadDigitalTwinSnapshot> deserialize_snapshot(
        const std::vector<std::uint8_t>& bytes);
    [[nodiscard]] static std::string to_json(const SquadDigitalTwinSnapshot& snapshot);
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_FIREFIGHTER_TWIN_TYPES_HPP
