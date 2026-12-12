#ifndef FIREVISION_SIMULATION_SIMULATION_TYPES_HPP
#define FIREVISION_SIMULATION_SIMULATION_TYPES_HPP

#include <cstdint>

#include "firevision/serialization/serialization.hpp"

namespace firevision::simulation {

inline constexpr std::uint32_t kSimulationScenarioMagic = 0x4656534DU; // "FVSM"
inline constexpr serialization::ContractVersion kSimulationScenarioVersion{1U, 0U, 0U};
inline constexpr std::uint32_t kSimulationEventJournalMagic = 0x4656454AU; // "FVEJ"
inline constexpr serialization::ContractVersion kSimulationEventJournalVersion{1U, 0U, 0U};
inline constexpr std::uint32_t kSimulationTimelineMagic = 0x4656544CU; // "FVTL"
inline constexpr serialization::ContractVersion kSimulationTimelineVersion{1U, 0U, 0U};
inline constexpr const char* kSimulatedEnvironmentTag = "SIMULATED";

// Deterministic 64-bit SplitMix/Xorshift PRNG with zero global mutable state.
class DeterministicPrng final {
public:
    explicit constexpr DeterministicPrng(std::uint64_t seed = 0x9E3779B97F4A7C15ULL) noexcept
        : state_(seed == 0ULL ? 0x9E3779B97F4A7C15ULL : seed) {}

    [[nodiscard]] constexpr std::uint64_t next_u64() noexcept {
        state_ += 0x9E3779B97F4A7C15ULL;
        std::uint64_t z = state_;
        z = (z ^ (z >> 30U)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27U)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31U);
    }

    [[nodiscard]] constexpr double next_unit_double() noexcept {
        constexpr double kScale = 1.0 / 9007199254740992.0; // 2^53
        return static_cast<double>(next_u64() >> 11U) * kScale;
    }

    [[nodiscard]] constexpr double next_range(double min_v, double max_v) noexcept {
        return min_v + (max_v - min_v) * next_unit_double();
    }

    [[nodiscard]] constexpr std::uint64_t state() const noexcept { return state_; }

private:
    std::uint64_t state_;
};

} // namespace firevision::simulation

#endif // FIREVISION_SIMULATION_SIMULATION_TYPES_HPP
