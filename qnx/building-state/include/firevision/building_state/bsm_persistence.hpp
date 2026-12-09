#ifndef FIREVISION_BUILDING_STATE_BSM_PERSISTENCE_HPP
#define FIREVISION_BUILDING_STATE_BSM_PERSISTENCE_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/core/status.hpp"
#include "firevision/serialization/serialization.hpp"

namespace firevision::building_state {

inline constexpr std::uint32_t kBsmCheckpointMagic = 0x4656434BU; // "FVCK"
inline constexpr serialization::ContractVersion kBsmCheckpointContractVersion{1U, 0U, 0U};
inline constexpr std::size_t kMaxCheckpointBytes = 32U * 1024U * 1024U;
inline constexpr std::size_t kMaxCheckpointSensors = 32768U;

/**
 * @brief Versioned, checksum-protected BSM recovery checkpoint (Phase 2.7).
 * @note Accelerates BSM recovery only; never replaces or weakens the append-only Emergency Black Box.
 */
struct BsmCheckpoint final : public serialization::Serializable {
    StaticBuildingDigitalModel static_model{};
    WorldStateSnapshot world_snapshot{};

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kBsmCheckpointContractVersion;
    }
};

/**
 * @brief Deterministic binary serializer with integrity checksum & versioned schema checks.
 */
class BsmCheckpointSerializer final : public serialization::BinarySerializer,
                                      public serialization::Deserializer {
public:
    [[nodiscard]] std::vector<std::uint8_t> serialize_bytes(
        const serialization::Serializable& obj) const override;

    [[nodiscard]] bool deserialize_bytes(const std::vector<std::uint8_t>& data,
                                         serialization::Serializable& out_obj) const override;
};

/**
 * @brief Bounded file-backed checkpoint store using atomic temp-file + rename replacement.
 */
class BsmCheckpointFileStore {
public:
    explicit BsmCheckpointFileStore(std::size_t max_bytes = kMaxCheckpointBytes) noexcept;

    [[nodiscard]] core::Status save(const std::string& file_path,
                                    const BsmCheckpoint& checkpoint) const;

    [[nodiscard]] core::Result<BsmCheckpoint> load(const std::string& file_path) const;

private:
    std::size_t max_bytes_{kMaxCheckpointBytes};
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_BSM_PERSISTENCE_HPP
