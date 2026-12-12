#ifndef FIREVISION_MISSION_MISSION_TYPES_HPP
#define FIREVISION_MISSION_MISSION_TYPES_HPP

#include <cstddef>
#include <cstdint>

#include "firevision/serialization/serialization.hpp"

namespace firevision::mission {

inline constexpr std::uint32_t kMissionDomainMagic = 0x46564D4EU;   // "FVMN"
inline constexpr std::uint32_t kMissionRecorderMagic = 0x46564D52U; // "FVMR"
inline constexpr serialization::ContractVersion kMissionContractVersion{1U, 0U, 0U};

inline constexpr std::size_t kMaxSimultaneousMissions = 500U;
inline constexpr std::size_t kMaxSimulatedOccupants = 1000U;
inline constexpr std::size_t kMaxFirefighterResponders = 100U;
inline constexpr std::size_t kMaxMissionTimelineEntries = 65536U;

} // namespace firevision::mission

#endif // FIREVISION_MISSION_MISSION_TYPES_HPP
