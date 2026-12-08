#include <cstdint>
#include <iostream>

// Phase 0 foundation verification test only.
// Confirms C++17 compilation, warning flags, and explicit target vs. host-only macros.
// Contains no operational FireVision logic.

#ifndef FIREVISION_TARGET_QNX
#error "FIREVISION_TARGET_QNX must be defined by CMake target firevision_phase0_metadata"
#endif

static_assert(__cplusplus >= 201703L, "FireVision requires at least C++17");

int main() {
    constexpr std::uint32_t kPhase = 0U;
    constexpr bool kIsQnxTarget = (FIREVISION_TARGET_QNX == 1);

    std::cout << "FireVision Phase " << kPhase << " foundation check: "
              << (kIsQnxTarget ? "QNX target build" : "host-only non-QNX build") << '\n';

    return 0;
}
