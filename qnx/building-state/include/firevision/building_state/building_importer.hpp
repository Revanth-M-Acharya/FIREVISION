#ifndef FIREVISION_BUILDING_STATE_BUILDING_IMPORTER_HPP
#define FIREVISION_BUILDING_STATE_BUILDING_IMPORTER_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "firevision/building_state/static_building_digital_model.hpp"
#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/core/status.hpp"
#include "firevision/errors/errors.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/time/time.hpp"

namespace firevision::building_state {

inline constexpr serialization::ContractVersion kBuildingImportSchemaVersion{1U, 0U, 0U};

enum class ImportFormat : std::uint8_t {
    Json = 0U,
    Ifc = 1U, ///< Future placeholder only (not implemented in Phase 2.9.1)
    Bim = 2U, ///< Future placeholder only (not implemented in Phase 2.9.1)
    Cad = 3U, ///< Future placeholder only (not implemented in Phase 2.9.1)
    Dxf = 4U  ///< Future placeholder only (not implemented in Phase 2.9.1)
};

struct ImportStatistics {
    std::size_t floors_imported{0U};
    std::size_t rooms_imported{0U};
    std::size_t corridors_imported{0U};
    std::size_t doors_imported{0U};
    std::size_t windows_imported{0U};
    std::size_t staircases_imported{0U};
    std::size_t elevators_imported{0U};
    std::size_t exits_imported{0U};
    std::size_t zones_imported{0U};
    std::size_t graph_nodes{0U};
    std::size_t graph_edges{0U};
    std::size_t warning_count{0U};
    std::size_t error_count{0U};
    time::Duration import_duration{};
};

struct ImportReport {
    std::string source_name{};
    ImportFormat format{ImportFormat::Json};
    serialization::ContractVersion schema_version{};
    std::vector<StaticValidationIssue> issues{};
    ImportStatistics statistics{};

    [[nodiscard]] bool is_valid() const noexcept {
        return statistics.error_count == 0U;
    }
};

/**
 * @brief Structured exception thrown on fatal import failures when throw-on-error API is used.
 */
class ImportException final : public std::runtime_error {
public:
    ImportException(errors::ErrorContext ctx, ImportReport report)
        : std::runtime_error("[" + ctx.component + "::" + ctx.operation + "] " + ctx.detail),
          context_(std::move(ctx)),
          report_(std::move(report)) {}

    [[nodiscard]] const errors::ErrorContext& context() const noexcept { return context_; }
    [[nodiscard]] const ImportReport& report() const noexcept { return report_; }

private:
    errors::ErrorContext context_;
    ImportReport report_;
};

struct BuildingImportResult {
    bool success{false};
    std::optional<StaticBuildingDigitalModel> digital_model{};
    ImportReport report{};
};

/**
 * @brief Validates parsed static models through Schema -> Domain -> Geometry -> Graph stages.
 */
class ImportValidator {
public:
    [[nodiscard]] StaticValidationReport validate_model(
        const StaticBuildingModel& model,
        const validation::ValidationContext& context) const;
};

/**
 * @brief Interface for format-specific static building importers.
 */
class IBuildingFormatImporter {
public:
    virtual ~IBuildingFormatImporter() = default;
    [[nodiscard]] virtual ImportFormat format() const noexcept = 0;
    [[nodiscard]] virtual bool is_supported() const noexcept = 0;
    [[nodiscard]] virtual BuildingImportResult import_from_string(
        const std::string& content,
        const std::string& source_name) const = 0;
};

// Future format placeholders (explicitly return unsupported error without parsing logic).
class IfcImporterPlaceholder final : public IBuildingFormatImporter {
public:
    [[nodiscard]] ImportFormat format() const noexcept override { return ImportFormat::Ifc; }
    [[nodiscard]] bool is_supported() const noexcept override { return false; }
    [[nodiscard]] BuildingImportResult import_from_string(
        const std::string& content, const std::string& source_name) const override;
};

class BimImporterPlaceholder final : public IBuildingFormatImporter {
public:
    [[nodiscard]] ImportFormat format() const noexcept override { return ImportFormat::Bim; }
    [[nodiscard]] bool is_supported() const noexcept override { return false; }
    [[nodiscard]] BuildingImportResult import_from_string(
        const std::string& content, const std::string& source_name) const override;
};

class CadImporterPlaceholder final : public IBuildingFormatImporter {
public:
    [[nodiscard]] ImportFormat format() const noexcept override { return ImportFormat::Cad; }
    [[nodiscard]] bool is_supported() const noexcept override { return false; }
    [[nodiscard]] BuildingImportResult import_from_string(
        const std::string& content, const std::string& source_name) const override;
};

class DxfImporterPlaceholder final : public IBuildingFormatImporter {
public:
    [[nodiscard]] ImportFormat format() const noexcept override { return ImportFormat::Dxf; }
    [[nodiscard]] bool is_supported() const noexcept override { return false; }
    [[nodiscard]] BuildingImportResult import_from_string(
        const std::string& content, const std::string& source_name) const override;
};

/**
 * @brief Deterministic Building Import Pipeline (JSON supported; IFC/BIM/CAD/DXF placeholders).
 */
class BuildingImporter {
public:
    explicit BuildingImporter(const time::TimeProvider* time_provider = nullptr) noexcept;

    [[nodiscard]] BuildingImportResult import_json_string(
        const std::string& json_content,
        const std::string& source_name = "<memory>") const;

    [[nodiscard]] BuildingImportResult import_json_file(const std::string& file_path) const;

    [[nodiscard]] BuildingImportResult import_with_format(
        ImportFormat format,
        const std::string& content,
        const std::string& source_name = "<memory>") const;

    [[nodiscard]] StaticBuildingDigitalModel import_json_file_or_throw(
        const std::string& file_path) const;

    [[nodiscard]] core::Result<std::unique_ptr<WorldStateManager>> import_into_world_manager(
        const std::string& file_path,
        time::Duration freshness_limit,
        const time::TimeProvider& time_provider,
        events::EventDispatcher* dispatcher = nullptr) const;

private:
    const time::TimeProvider* time_provider_{nullptr};
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_BUILDING_IMPORTER_HPP
