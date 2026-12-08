#ifndef FIREVISION_CONTRACTS_CONTRACT_METADATA_HPP
#define FIREVISION_CONTRACTS_CONTRACT_METADATA_HPP

#include <cstdint>

namespace firevision::contracts {

/**
 * @brief Semantic version for FireVision service and IPC contracts.
 */
struct ContractVersion {
    std::uint16_t major{1U};
    std::uint16_t minor{0U};
    std::uint16_t patch{0U};

    /**
     * @brief Forward-compatibility check: same major version and producer minor >= consumer minor.
     */
    [[nodiscard]] constexpr bool is_forward_compatible_with(
        const ContractVersion& required) const noexcept {
        return major == required.major && minor >= required.minor;
    }

    [[nodiscard]] constexpr bool operator==(const ContractVersion& other) const noexcept {
        return major == other.major && minor == other.minor && patch == other.patch;
    }
};

enum class CompatibilityPolicy : std::uint8_t {
    StrictMajorMinorForward = 0U, ///< Same major, minor >= required minor
    ExactMatch = 1U               ///< Exact major.minor.patch required
};

template <typename Payload>
struct ContractEnvelope {
    ContractVersion version{};
    std::uint64_t correlation_id{0U};
    std::uint64_t timestamp_ms{0U};
    Payload payload{};
};

} // namespace firevision::contracts

#endif // FIREVISION_CONTRACTS_CONTRACT_METADATA_HPP
