#include "test_harness.hpp"

#include <fstream>
#include <sstream>
#include <string>

#include "firevision/building_state/building_importer.hpp"

namespace {

std::string read_text_file(const std::string& path) {
    std::ifstream ifs(path);
    FV_ASSERT(ifs.is_open());
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return oss.str();
}

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::building_state;

    const std::string fixture_path =
        std::string(FIREVISION_SOURCE_DIR) + "/tests/fixtures/synthetic_building_v1.json";

    const time::DefaultTimeProvider tp;
    const BuildingImporter importer(&tp);

    // 1. Valid JSON file import -> StaticBuildingDigitalModel + ImportReport + ImportStatistics
    const BuildingImportResult res1 = importer.import_json_file(fixture_path);
    FV_ASSERT(res1.success);
    FV_ASSERT(res1.report.is_valid());
    FV_ASSERT(res1.report.format == ImportFormat::Json);
    FV_ASSERT(res1.report.schema_version == kBuildingImportSchemaVersion);
    FV_ASSERT(res1.report.statistics.error_count == 0U);
    FV_ASSERT(res1.report.statistics.floors_imported == 2U);
    FV_ASSERT(res1.report.statistics.rooms_imported == 2U);
    FV_ASSERT(res1.report.statistics.corridors_imported == 1U);
    FV_ASSERT(res1.report.statistics.doors_imported == 2U);
    FV_ASSERT(res1.report.statistics.windows_imported == 1U);
    FV_ASSERT(res1.report.statistics.staircases_imported == 1U);
    FV_ASSERT(res1.report.statistics.elevators_imported == 1U);
    FV_ASSERT(res1.report.statistics.exits_imported == 1U);
    FV_ASSERT(res1.report.statistics.zones_imported == 1U);
    FV_ASSERT(res1.report.statistics.graph_nodes > 0U);
    FV_ASSERT(res1.report.statistics.graph_edges > 0U);
    FV_ASSERT(res1.report.statistics.import_duration.nanoseconds() >= 0);
    FV_ASSERT(res1.digital_model.has_value());
    FV_ASSERT(res1.digital_model->model().identity.id.value() == 901U);

    // 2. Deterministic loading: repeated import yields identical digital model and graph counts
    const BuildingImportResult res2 = importer.import_json_file(fixture_path);
    FV_ASSERT(res2.success);
    FV_ASSERT(res2.digital_model.has_value());
    FV_ASSERT(res2.report.statistics.graph_nodes == res1.report.statistics.graph_nodes);
    FV_ASSERT(res2.report.statistics.graph_edges == res1.report.statistics.graph_edges);
    FV_ASSERT(res2.digital_model->model().floors.floors.size() ==
              res1.digital_model->model().floors.floors.size());
    FV_ASSERT(res2.digital_model->model().rooms.rooms.size() ==
              res1.digital_model->model().rooms.rooms.size());

    // 3. Schema forward/backward minor compatibility (1.2.0 accepted, 2.0.0 rejected)
    std::string raw_json = read_text_file(fixture_path);
    const std::size_t ver_pos = raw_json.find("\"1.0.0\"");
    FV_ASSERT(ver_pos != std::string::npos);

    std::string minor_bump = raw_json;
    minor_bump.replace(ver_pos, 7U, "\"1.2.0\"");
    const BuildingImportResult minor_res = importer.import_json_string(minor_bump, "minor_1_2.json");
    FV_ASSERT(minor_res.success);
    FV_ASSERT(minor_res.report.schema_version.major == 1U);
    FV_ASSERT(minor_res.report.schema_version.minor == 2U);

    std::string major_bump = raw_json;
    major_bump.replace(ver_pos, 7U, "\"2.0.0\"");
    const BuildingImportResult major_res = importer.import_json_string(major_bump, "major_2_0.json");
    FV_ASSERT(!major_res.success);
    FV_ASSERT(!major_res.report.is_valid());
    FV_ASSERT(major_res.report.statistics.error_count >= 1U);
    FV_ASSERT(major_res.report.issues.front().code == "IMP-SCH-COMPAT");

    // 4. Syntax & missing-field human-readable errors + ImportException
    const BuildingImportResult syntax_err =
        importer.import_json_string("{ \"schema_version\": ", "broken.json");
    FV_ASSERT(!syntax_err.success);
    FV_ASSERT(syntax_err.report.issues.front().code == "IMP-JSON-001");
    FV_ASSERT(!syntax_err.report.issues.front().message.empty());

    const BuildingImportResult missing_err =
        importer.import_json_string("{\"schema_version\":\"1.0.0\"}", "missing.json");
    FV_ASSERT(!missing_err.success);
    FV_ASSERT(missing_err.report.statistics.error_count >= 1U);

    bool threw_import_exception = false;
    try {
        (void)importer.import_json_file_or_throw("/nonexistent/path/missing_building.json");
    } catch (const ImportException& ex) {
        threw_import_exception = true;
        FV_ASSERT(!ex.report().is_valid());
        FV_ASSERT(ex.context().category == errors::ErrorCategory::Configuration);
    }
    FV_ASSERT(threw_import_exception);

    // 5. Domain / geometry / graph validation failure via ImportValidator
    std::string bad_domain = raw_json;
    const std::size_t count_pos = bad_domain.find("\"declared_floor_count\": 2");
    FV_ASSERT(count_pos != std::string::npos);
    bad_domain.replace(count_pos, 25U, "\"declared_floor_count\": 9");
    const BuildingImportResult domain_fail = importer.import_json_string(bad_domain, "bad_count.json");
    FV_ASSERT(!domain_fail.success);
    FV_ASSERT(!domain_fail.report.is_valid());

    // 6. Direct WorldStateManager construction from imported JSON
    const auto mgr_res = importer.import_into_world_manager(
        fixture_path, time::Duration::from_seconds(5), tp, nullptr);
    FV_ASSERT(mgr_res.ok());
    const auto* mgr = mgr_res.value().get();
    FV_ASSERT(mgr != nullptr);
    FV_ASSERT(mgr->static_digital_model().model().identity.id.value() == 901U);

    // 7. Future placeholders (IFC, BIM, CAD, DXF) report unsupported cleanly without crashing
    const IfcImporterPlaceholder ifc;
    const BimImporterPlaceholder bim;
    const CadImporterPlaceholder cad;
    const DxfImporterPlaceholder dxf;
    FV_ASSERT(!ifc.is_supported());
    FV_ASSERT(!bim.is_supported());
    FV_ASSERT(!cad.is_supported());
    FV_ASSERT(!dxf.is_supported());

    for (const ImportFormat fmt :
         {ImportFormat::Ifc, ImportFormat::Bim, ImportFormat::Cad, ImportFormat::Dxf}) {
        const BuildingImportResult ph = importer.import_with_format(fmt, "", "model.placeholder");
        FV_ASSERT(!ph.success);
        FV_ASSERT(ph.report.format == fmt);
        FV_ASSERT(!ph.report.issues.empty());
        FV_ASSERT(ph.report.issues.front().code == "IMP-FMT-UNSUPPORTED");
    }

    return 0;
}
