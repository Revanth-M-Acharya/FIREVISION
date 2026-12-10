#ifndef FIREVISION_BUILDING_STATE_STATIC_BUILDING_DIGITAL_MODEL_HPP
#define FIREVISION_BUILDING_STATE_STATIC_BUILDING_DIGITAL_MODEL_HPP

#include <cstdint>
#include <vector>

#include "firevision/building_state/building_graph.hpp"
#include "firevision/building_state/static_building_validator.hpp"
#include "firevision/core/status.hpp"
#include "firevision/domain/building_state.hpp"
#include "firevision/serialization/serialization.hpp"

namespace firevision::building_state {

inline constexpr std::uint32_t kStaticDigitalModelMagic = 0x4656534DU; // "FVSM"
inline constexpr serialization::ContractVersion kStaticDigitalModelContractVersion{1U, 0U, 0U};

/**
 * @brief Complete integrated static Building Digital Model (Phase 2.1.1-2.1.8).
 * @note Static topology and metadata only; contains no dynamic state, sensors, or hazards.
 */
class StaticBuildingDigitalModel final : public serialization::Serializable {
public:
    StaticBuildingDigitalModel() = default;
    StaticBuildingDigitalModel(const StaticBuildingDigitalModel&);
    StaticBuildingDigitalModel(StaticBuildingDigitalModel&&) noexcept;
    StaticBuildingDigitalModel& operator=(const StaticBuildingDigitalModel&);
    StaticBuildingDigitalModel& operator=(StaticBuildingDigitalModel&&) noexcept;
    ~StaticBuildingDigitalModel() override;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kStaticDigitalModelContractVersion;
    }

    [[nodiscard]] const StaticBuildingModel& model() const noexcept { return model_; }
    [[nodiscard]] const BuildingGraph& graph() const noexcept { return graph_; }
    [[nodiscard]] const StaticValidationReport& validation_report() const noexcept { return report_; }

    /**
     * @brief Projects the validated static model into the canonical domain::BuildingState snapshot.
     */
    [[nodiscard]] domain::BuildingState to_domain_building_state() const;

private:
    friend class StaticBuildingDigitalModelFactory;
    friend class StaticBuildingDigitalModelSerializer;

    StaticBuildingModel model_{};
    BuildingGraph graph_{};
    StaticValidationReport report_{};
};

class StaticBuildingDigitalModelFactory {
public:
    [[nodiscard]] static core::Result<StaticBuildingDigitalModel> create(
        const StaticBuildingModel& model,
        const validation::ValidationContext& context);
};

class StaticBuildingDigitalModelSerializer final : public serialization::BinarySerializer,
                                                   public serialization::Deserializer {
public:
    [[nodiscard]] std::vector<std::uint8_t> serialize_bytes(
        const serialization::Serializable& obj) const override;

    [[nodiscard]] bool deserialize_bytes(const std::vector<std::uint8_t>& data,
                                         serialization::Serializable& out_obj) const override;
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_STATIC_BUILDING_DIGITAL_MODEL_HPP
