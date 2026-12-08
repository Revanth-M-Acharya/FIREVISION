#ifndef FIREVISION_UNITS_UNITS_HPP
#define FIREVISION_UNITS_UNITS_HPP

#include <ostream>
#include <string>

namespace firevision::units {

/**
 * @brief Strongly typed, immutable, constexpr-capable physical unit wrapper.
 * @tparam Tag Phantom tag type identifying the physical quantity and unit symbol.
 */
template <typename Tag>
class Quantity {
public:
    constexpr Quantity() noexcept = default;
    explicit constexpr Quantity(double raw_value) noexcept : value_(raw_value) {}

    [[nodiscard]] constexpr double value() const noexcept {
        return value_;
    }

    [[nodiscard]] constexpr Quantity operator+(const Quantity& other) const noexcept {
        return Quantity(value_ + other.value_);
    }

    [[nodiscard]] constexpr Quantity operator-(const Quantity& other) const noexcept {
        return Quantity(value_ - other.value_);
    }

    [[nodiscard]] constexpr Quantity operator-() const noexcept {
        return Quantity(-value_);
    }

    [[nodiscard]] constexpr bool operator==(const Quantity& other) const noexcept {
        return value_ == other.value_;
    }

    [[nodiscard]] constexpr bool operator!=(const Quantity& other) const noexcept {
        return value_ != other.value_;
    }

    [[nodiscard]] constexpr bool operator<(const Quantity& other) const noexcept {
        return value_ < other.value_;
    }

    [[nodiscard]] constexpr bool operator<=(const Quantity& other) const noexcept {
        return value_ <= other.value_;
    }

    [[nodiscard]] constexpr bool operator>(const Quantity& other) const noexcept {
        return value_ > other.value_;
    }

    [[nodiscard]] constexpr bool operator>=(const Quantity& other) const noexcept {
        return value_ >= other.value_;
    }

    [[nodiscard]] std::string to_string() const {
        return std::to_string(value_) + " " + Tag::kUnitSymbol;
    }

private:
    double value_{0.0};
};

template <typename Tag>
inline std::ostream& operator<<(std::ostream& os, const Quantity<Tag>& q) {
    return os << q.value() << ' ' << Tag::kUnitSymbol;
}

struct TemperatureTag { static constexpr const char* kUnitSymbol = "K"; };
struct DistanceTag { static constexpr const char* kUnitSymbol = "m"; };
struct SpeedTag { static constexpr const char* kUnitSymbol = "m/s"; };
struct VelocityTag { static constexpr const char* kUnitSymbol = "m/s"; };
struct TimeTag { static constexpr const char* kUnitSymbol = "s"; };
struct MassTag { static constexpr const char* kUnitSymbol = "kg"; };
struct AreaTag { static constexpr const char* kUnitSymbol = "m^2"; };
struct VolumeTag { static constexpr const char* kUnitSymbol = "m^3"; };
struct SmokeDensityTag { static constexpr const char* kUnitSymbol = "1/m"; };
struct GasConcentrationTag { static constexpr const char* kUnitSymbol = "ppm"; };
struct VisibilityTag { static constexpr const char* kUnitSymbol = "m"; };
struct HumidityTag { static constexpr const char* kUnitSymbol = "%RH"; };
struct PressureTag { static constexpr const char* kUnitSymbol = "Pa"; };

using Temperature = Quantity<TemperatureTag>;           ///< Thermodynamic temperature (Kelvin).
using Distance = Quantity<DistanceTag>;                 ///< Linear distance (meters).
using Speed = Quantity<SpeedTag>;                       ///< Scalar speed (m/s).
using Velocity = Quantity<VelocityTag>;                 ///< Signed directional velocity component (m/s).
using Time = Quantity<TimeTag>;                         ///< Physical time interval (seconds).
using Mass = Quantity<MassTag>;                         ///< Mass (kilograms).
using Area = Quantity<AreaTag>;                         ///< Surface area (m^2).
using Volume = Quantity<VolumeTag>;                     ///< Spatial volume (m^3).
using SmokeDensity = Quantity<SmokeDensityTag>;         ///< Optical smoke extinction/density (1/m).
using GasConcentration = Quantity<GasConcentrationTag>; ///< Gas concentration (ppm).
using Visibility = Quantity<VisibilityTag>;             ///< Optical visibility range (meters).
using Humidity = Quantity<HumidityTag>;                 ///< Relative humidity (%RH).
using Pressure = Quantity<PressureTag>;                 ///< Pressure (Pascals).

} // namespace firevision::units

#endif // FIREVISION_UNITS_UNITS_HPP
