#ifndef FIREVISION_DIGITAL_TWIN_VISUALIZERS_SENSOR_VISUALIZER_HPP
#define FIREVISION_DIGITAL_TWIN_VISUALIZERS_SENSOR_VISUALIZER_HPP

#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/digital_twin/digital_twin_types.hpp"
#include "firevision/digital_twin/scene/layer_manager.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/sensors/sensor_event_types.hpp"
#include "firevision/sensors/sensor_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::digital_twin {

enum class SensorGlyphShape : std::uint8_t {
    Circle = 0U,
    Diamond = 1U,
    Triangle = 2U,
    Hexagon = 3U,
    CameraCone = 4U,
    RadarArc = 5U,
    PortalBadge = 6U
};

enum class SensorCommsLinkStatus : std::uint8_t {
    Connected = 0U,
    WeakSignal = 1U,
    Offline = 2U,
    WatchdogExpired = 3U
};

[[nodiscard]] constexpr const char* to_string(SensorCommsLinkStatus st) noexcept {
    switch (st) {
        case SensorCommsLinkStatus::Connected: return "CONNECTED";
        case SensorCommsLinkStatus::WeakSignal: return "WEAK";
        case SensorCommsLinkStatus::Offline: return "OFFLINE";
        case SensorCommsLinkStatus::WatchdogExpired: return "WATCHDOG";
    }
    return "OFFLINE";
}

struct SensorVisualState {
    std::uint64_t sensor_id{0U};
    sensors::UniversalSensorType type{sensors::UniversalSensorType::Unspecified};
    SensorGlyphShape glyph_shape{SensorGlyphShape::Circle};
    std::uint64_t building_id{0U};
    std::uint64_t floor_id{0U};
    std::uint64_t zone_id{0U};
    std::uint64_t room_id{0U};
    geometry::Point3D position{};

    sensors::SensorOperationalStatus operational_status{
        sensors::SensorOperationalStatus::Provisioned};
    sensors::SensorHealth health{sensors::SensorHealth::Unknown};
    sensors::SensorDataQuality quality{sensors::SensorDataQuality::Unknown};
    double battery_percent{100.0};
    double confidence{0.0};
    double signal_quality{1.0};
    double rssi_dbm{-60.0};
    SensorCommsLinkStatus comms_status{SensorCommsLinkStatus::Connected};

    bool alarm_active{false};
    bool offline{false};
    bool simulated{false};
    EpistemicVisualStatus epistemic{EpistemicVisualStatus::Unknown};

    double calibrated_value{0.0};
    bool binary_state{false};
    std::string unit_symbol{};
    std::string formatted_readout{};
    std::uint64_t sequence{0U};
    time::Timestamp last_sample_at{};
    ColorRgba glyph_color{palette::kUnknownStale};

    [[nodiscard]] bool operator==(const SensorVisualState& other) const noexcept;
};

struct SensorVisualizationFrame {
    time::Timestamp generated_at{};
    std::optional<std::uint64_t> active_floor_filter{};
    double blink_phase{0.0};
    std::size_t total_sensors{0U};
    std::size_t alarm_count{0U};
    std::size_t offline_count{0U};

    std::vector<SensorVisualState> sensors{};
    std::vector<TwinMeshData> glyph_meshes{};
    std::vector<TwinLabelItem> labels{};

    SensorVisualizationFrame() = default;
    SensorVisualizationFrame(const SensorVisualizationFrame& other);
    SensorVisualizationFrame(SensorVisualizationFrame&& other) noexcept = default;
    SensorVisualizationFrame& operator=(const SensorVisualizationFrame& other);
    SensorVisualizationFrame& operator=(SensorVisualizationFrame&& other) noexcept = default;
    ~SensorVisualizationFrame() = default;
};

// Live 25-modality Sensor Visualizer subscribing directly to Phase 3.2 SensorEventBus (Phase 4.3).
class SensorVisualizer final : public sensors::ISensorBusSubscriber {
public:
    explicit SensorVisualizer(std::string visualizer_id = "dt-sensor-visualizer");
    ~SensorVisualizer() override = default;

    SensorVisualizer(const SensorVisualizer&) = delete;
    SensorVisualizer& operator=(const SensorVisualizer&) = delete;

    // ISensorBusSubscriber entrypoint
    [[nodiscard]] std::string subscriber_name() const override { return id_; }
    [[nodiscard]] sensors::DeliveryAck on_sensor_event(
        const sensors::SensorEvent& event) override;

    // Direct descriptor & radio/battery updates
    void upsert_descriptor(const sensors::UniversalSensorDescriptor& desc);
    void update_telemetry_link(std::uint64_t sensor_id,
                               double battery_percent,
                               double signal_quality,
                               double rssi_dbm);
    std::size_t evaluate_offline_timeouts(const time::Timestamp& now,
                                          std::uint64_t timeout_ns = 10000000000ULL);
    bool remove_sensor(std::uint64_t sensor_id);

    void set_floor_filter(std::optional<std::uint64_t> floor_id);
    void set_type_filter(std::optional<sensors::UniversalSensorType> type);

    [[nodiscard]] SensorVisualizationFrame build_frame(
        const time::Timestamp& now,
        double blink_phase = 0.0) const;
    [[nodiscard]] std::optional<SensorVisualState> find_sensor(std::uint64_t sensor_id) const;
    [[nodiscard]] std::size_t sensor_count() const noexcept;

    [[nodiscard]] static SensorGlyphShape shape_for(
        sensors::UniversalSensorType type) noexcept;

private:
    std::string id_;
    mutable std::mutex mutex_{};
    std::map<std::uint64_t, SensorVisualState> sensors_{};
    std::optional<std::uint64_t> floor_filter_{};
    std::optional<sensors::UniversalSensorType> type_filter_{};
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_VISUALIZERS_SENSOR_VISUALIZER_HPP
