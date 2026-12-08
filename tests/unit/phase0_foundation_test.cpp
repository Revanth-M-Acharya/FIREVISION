#include <cstdint>
#include <iostream>

#include "shared/contracts/contract_version.hpp"

// Phase 0 foundation verification test only.
// Confirms C++17 compilation, warning flags, explicit target vs. host-only macros,
// and shared contract header availability. Contains no operational FireVision logic.

#ifndef FIREVISION_TARGET_QNX
#error "FIREVISION_TARGET_QNX must be defined by CMake target firevision_phase0_metadata"
#endif

static_assert(__cplusplus >= 201703L, "FireVision requires at least C++17");
static_assert(firevision::contracts::kMaxIpcPayloadBytes > 0U,
              "IPC payload bound must be strictly positive");

int main() {
    constexpr std::uint32_t kPhase = 0U;
    constexpr bool kIsQnxTarget = (FIREVISION_TARGET_QNX == 1);

    std::cout << "FireVision Phase " << kPhase << " foundation check: "
              << (kIsQnxTarget ? "QNX target build" : "host-only non-QNX build")
              << " (contract v" << firevision::contracts::kContractSchemaMajor << '.'
              << firevision::contracts::kContractSchemaMinor << ")\n";

    return 0;
}
