#pragma once

#include <cstddef>
#include <cstdint>

namespace firevision::contracts {

// Phase 0 baseline contract metadata (no operational schemas in Phase 0).
inline constexpr std::uint16_t kContractSchemaMajor = 0U;
inline constexpr std::uint16_t kContractSchemaMinor = 1U;
inline constexpr std::size_t kMaxIpcPayloadBytes = 65536U;

} // namespace firevision::contracts
