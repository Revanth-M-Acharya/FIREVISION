#include "firevision/building_state/building_importer.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "json_reader.hpp"

namespace firevision::building_state {

namespace {

using detail::JsonArray;
using detail::JsonObject;
using detail::JsonValue;

void add_schema_issue(ImportReport& report,
                      const std::string& code,
                      const std::string& path,
                      const std::string& msg) {
    report.issues.push_back(StaticValidationIssue{
        code, DiagnosticSeverity::Error, "BuildingImportSchema", path, path + ": " + msg});
    ++report.statistics.error_count;
}

bool parse_semver(const std::string& raw, serialization::ContractVersion& out) {
    std::uint32_t parts[3] = {0U, 0U, 0U};
    std::size_t idx = 0U;
    std::istringstream iss(raw);
    std::string tok;
    while (std::getline(iss, tok, '.')) {
        if (idx >= 3U || tok.empty()) {
            return false;
        }
        for (char ch : tok) {
            if (ch < '0' || ch > '9') {
                return false;
            }
        }
        parts[idx++] = static_cast<std::uint32_t>(std::stoul(tok));
    }
    if (idx != 3U) {
        return false;
    }
    out.major = static_cast<std::uint16_t>(parts[0]);
    out.minor = static_cast<std::uint16_t>(parts[1]);
    out.patch = static_cast<std::uint16_t>(parts[2]);
    return true;
}

const JsonValue* find_field(const JsonObject& obj, const std::string& key) {
    const auto it = obj.find(key);
    return (it != obj.end()) ? &it->second : nullptr;
}

bool read_req_string(const JsonObject& obj,
                     const std::string& key,
                     const std::string& path,
                     std::string& out,
                     ImportReport& report) {
    const JsonValue* v = find_field(obj, key);
    if (v == nullptr || !v->is_string()) {
        add_schema_issue(report, "IMP-SCH-001", path + "." + key, "missing required string");
        return false;
    }
    out = *v->as_string();
    return true;
}

void read_opt_string(const JsonObject& obj,
                     const std::string& key,
                     const std::string& path,
                     std::string& out,
                     ImportReport& report) {
    const JsonValue* v = find_field(obj, key);
    if (v == nullptr || v->is_null()) {
        return;
    }
    if (!v->is_string()) {
        add_schema_issue(report, "IMP-SCH-002", path + "." + key, "expected string");
        return;
    }
    out = *v->as_string();
}

bool read_req_double(const JsonObject& obj,
                     const std::string& key,
                     const std::string& path,
                     double& out,
                     ImportReport& report) {
    const JsonValue* v = find_field(obj, key);
    if (v == nullptr || !v->is_number()) {
        add_schema_issue(report, "IMP-SCH-003", path + "." + key, "missing required number");
        return false;
    }
    out = *v->as_number();
    return true;
}

bool read_req_uint64(const JsonObject& obj,
                     const std::string& key,
                     const std::string& path,
                     std::uint64_t& out,
                     ImportReport& report) {
    double d = 0.0;
    if (!read_req_double(obj, key, path, d, report)) {
        return false;
    }
    if (!std::isfinite(d) || d < 0.0 || std::floor(d) != d) {
        add_schema_issue(report, "IMP-SCH-004", path + "." + key,
                         "expected non-negative integer");
        return false;
    }
    out = static_cast<std::uint64_t>(d);
    return true;
}

bool read_req_int32(const JsonObject& obj,
                    const std::string& key,
                    const std::string& path,
                    std::int32_t& out,
                    ImportReport& report) {
    double d = 0.0;
    if (!read_req_double(obj, key, path, d, report)) {
        return false;
    }
    if (!std::isfinite(d) || std::floor(d) != d) {
        add_schema_issue(report, "IMP-SCH-005", path + "." + key, "expected integer");
        return false;
    }
    out = static_cast<std::int32_t>(d);
    return true;
}

bool read_opt_bool(const JsonObject& obj,
                   const std::string& key,
                   const std::string& path,
                   bool default_val,
                   bool& out,
                   ImportReport& report) {
    const JsonValue* v = find_field(obj, key);
    if (v == nullptr) {
        out = default_val;
        return true;
    }
    if (!v->is_bool()) {
        add_schema_issue(report, "IMP-SCH-006", path + "." + key, "expected boolean");
        return false;
    }
    out = *v->as_bool();
    return true;
}

BuildingClassification parse_building_class(const std::string& s) {
    if (s == "Residential") return BuildingClassification::Residential;
    if (s == "Commercial") return BuildingClassification::Commercial;
    if (s == "Industrial") return BuildingClassification::Industrial;
    if (s == "Institutional") return BuildingClassification::Institutional;
    if (s == "MixedUse") return BuildingClassification::MixedUse;
    if (s == "CriticalInfrastructure") return BuildingClassification::CriticalInfrastructure;
    return BuildingClassification::Unspecified;
}

ProvenanceKind parse_provenance(const std::string& s) {
    if (s == "VerifiedFacilityMap") return ProvenanceKind::VerifiedFacilityMap;
    if (s == "ManualEntry") return ProvenanceKind::ManualEntry;
    if (s == "SyntheticDemo") return ProvenanceKind::SyntheticDemo;
    return ProvenanceKind::Unspecified;
}

FloorKind parse_floor_kind(const std::string& s) {
    if (s == "Basement") return FloorKind::Basement;
    if (s == "Ground") return FloorKind::Ground;
    if (s == "Mezzanine") return FloorKind::Mezzanine;
    if (s == "Standard") return FloorKind::Standard;
    if (s == "Roof") return FloorKind::Roof;
    return FloorKind::Unspecified;
}

RoomType parse_room_type(const std::string& s) {
    if (s == "Office") return RoomType::Office;
    if (s == "Lobby") return RoomType::Lobby;
    if (s == "Utility") return RoomType::Utility;
    if (s == "Mechanical") return RoomType::Mechanical;
    if (s == "StairLanding") return RoomType::StairLanding;
    if (s == "Refuge") return RoomType::Refuge;
    if (s == "Storage") return RoomType::Storage;
    if (s == "Medical") return RoomType::Medical;
    if (s == "Other") return RoomType::Other;
    return RoomType::Unspecified;
}

ZoneClassification parse_zone_class(const std::string& s) {
    if (s == "General") return ZoneClassification::General;
    if (s == "FireCompartment") return ZoneClassification::FireCompartment;
    if (s == "SmokeCompartment") return ZoneClassification::SmokeCompartment;
    if (s == "RefugeArea") return ZoneClassification::RefugeArea;
    if (s == "StagingArea") return ZoneClassification::StagingArea;
    if (s == "OperationalSector") return ZoneClassification::OperationalSector;
    return ZoneClassification::Unspecified;
}

SpaceKind parse_space_kind(const std::string& s) {
    if (s == "Room") return SpaceKind::Room;
    if (s == "Corridor") return SpaceKind::Corridor;
    if (s == "Staircase") return SpaceKind::Staircase;
    if (s == "Elevator") return SpaceKind::Elevator;
    if (s == "Exit") return SpaceKind::Exit;
    if (s == "Exterior") return SpaceKind::Exterior;
    return SpaceKind::Unspecified;
}

geometry::Point2D parse_point2d(const JsonObject& obj, const std::string& path, ImportReport& report) {
    geometry::Point2D pt{};
    (void)read_req_double(obj, "x", path, pt.x, report);
    (void)read_req_double(obj, "y", path, pt.y, report);
    return pt;
}

geometry::Point3D parse_point3d(const JsonObject& obj, const std::string& path, ImportReport& report) {
    geometry::Point3D pt{};
    (void)read_req_double(obj, "x", path, pt.x, report);
    (void)read_req_double(obj, "y", path, pt.y, report);
    (void)read_req_double(obj, "z", path, pt.z, report);
    return pt;
}

geometry::Polygon parse_polygon(const JsonArray& arr, const std::string& path, ImportReport& report) {
    geometry::Polygon poly;
    poly.vertices.reserve(arr.size());
    for (std::size_t i = 0U; i < arr.size(); ++i) {
        const std::string vpath = path + "[" + std::to_string(i) + "]";
        const auto* vobj = arr[i].as_object();
        if (vobj == nullptr) {
            add_schema_issue(report, "IMP-SCH-007", vpath, "expected {x, y} object");
            continue;
        }
        poly.vertices.push_back(parse_point2d(*vobj, vpath, report));
    }
    return poly;
}

SpaceRef parse_space_ref(const JsonObject& obj, const std::string& path, ImportReport& report) {
    SpaceRef ref{};
    std::string kind_s;
    if (read_req_string(obj, "kind", path, kind_s, report)) {
        ref.kind = parse_space_kind(kind_s);
        if (ref.kind == SpaceKind::Unspecified) {
            add_schema_issue(report, "IMP-SCH-008", path + ".kind",
                             "unknown SpaceKind: " + kind_s);
        }
    }
    if (ref.kind == SpaceKind::Exterior) {
        ref.id = 0U;
    } else {
        (void)read_req_uint64(obj, "id", path, ref.id, report);
    }
    return ref;
}

BuildingImportResult make_unsupported_placeholder(ImportFormat fmt,
                                                  const std::string& name,
                                                  const std::string& source_name) {
    BuildingImportResult res;
    res.success = false;
    res.report.source_name = source_name;
    res.report.format = fmt;
    add_schema_issue(res.report, "IMP-FMT-UNSUPPORTED", "format",
                     name + " importer is a Phase 2.9.1 placeholder only (JSON is the only supported format)");
    return res;
}

} // namespace

StaticValidationReport ImportValidator::validate_model(
    const StaticBuildingModel& model,
    const validation::ValidationContext& context) const {
    const StaticBuildingValidator validator;
    return validator.validate(model, context);
}

BuildingImportResult IfcImporterPlaceholder::import_from_string(
    const std::string& /*content*/, const std::string& source_name) const {
    return make_unsupported_placeholder(ImportFormat::Ifc, "IFC", source_name);
}

BuildingImportResult BimImporterPlaceholder::import_from_string(
    const std::string& /*content*/, const std::string& source_name) const {
    return make_unsupported_placeholder(ImportFormat::Bim, "BIM", source_name);
}

BuildingImportResult CadImporterPlaceholder::import_from_string(
    const std::string& /*content*/, const std::string& source_name) const {
    return make_unsupported_placeholder(ImportFormat::Cad, "CAD", source_name);
}

BuildingImportResult DxfImporterPlaceholder::import_from_string(
    const std::string& /*content*/, const std::string& source_name) const {
    return make_unsupported_placeholder(ImportFormat::Dxf, "DXF", source_name);
}

BuildingImporter::BuildingImporter(const time::TimeProvider* time_provider) noexcept
    : time_provider_(time_provider) {}

BuildingImportResult BuildingImporter::import_json_string(const std::string& json_content,
                                                          const std::string& source_name) const {
    const time::Timestamp start_ts =
        (time_provider_ != nullptr) ? time_provider_->steady_clock().now() : time::Timestamp{};

    BuildingImportResult result;
    result.report.source_name = source_name;
    result.report.format = ImportFormat::Json;

    auto finish_timing = [&]() {
        if (time_provider_ != nullptr) {
            result.report.statistics.import_duration =
                time_provider_->steady_clock().now().elapsed_since(start_ts);
        }
    };

    // Stage 1: Parse JSON
    const auto root_res = detail::parse_json(json_content);
    if (!root_res.ok()) {
        add_schema_issue(result.report, "IMP-JSON-001", "root", root_res.status().message);
        finish_timing();
        return result;
    }
    const auto* root = root_res.value().as_object();
    if (root == nullptr) {
        add_schema_issue(result.report, "IMP-JSON-002", "root", "JSON root must be an object");
        finish_timing();
        return result;
    }

    // Stage 2: Schema Version Validation (backward/forward minor compatibility on major == 1)
    std::string schema_str;
    if (!read_req_string(*root, "schema_version", "root", schema_str, result.report)) {
        finish_timing();
        return result;
    }
    serialization::ContractVersion ver{};
    if (!parse_semver(schema_str, ver)) {
        add_schema_issue(result.report, "IMP-SCH-VER", "root.schema_version",
                         "invalid semver string: " + schema_str);
        finish_timing();
        return result;
    }
    result.report.schema_version = ver;
    if (!ver.is_forward_compatible_with(kBuildingImportSchemaVersion)) {
        add_schema_issue(result.report, "IMP-SCH-COMPAT", "root.schema_version",
                         "incompatible schema version " + schema_str + " (expected 1.x.x)");
        finish_timing();
        return result;
    }

    StaticBuildingModel model;

    // Parse identity
    const JsonValue* id_val = find_field(*root, "identity");
    if (id_val == nullptr || !id_val->is_object()) {
        add_schema_issue(result.report, "IMP-SCH-010", "identity", "missing required object");
    } else {
        const auto& id_obj = *id_val->as_object();
        std::uint64_t bid = 0U;
        if (read_req_uint64(id_obj, "id", "identity", bid, result.report)) {
            model.identity.id = domain::ids::BuildingId(bid);
        }
        (void)read_req_string(id_obj, "name", "identity", model.identity.name, result.report);

        std::string cls_s;
        if (read_req_string(id_obj, "classification", "identity", cls_s, result.report)) {
            model.identity.classification = parse_building_class(cls_s);
        }
        std::uint64_t fc = 0U;
        if (read_req_uint64(id_obj, "declared_floor_count", "identity", fc, result.report)) {
            model.identity.declared_floor_count = static_cast<std::uint32_t>(fc);
        }

        if (const auto* site_v = find_field(id_obj, "site"); site_v != nullptr && site_v->is_object()) {
            const auto& site_obj = *site_v->as_object();
            (void)read_req_string(site_obj, "site_id", "identity.site",
                                  model.identity.site.site_id, result.report);
            read_opt_string(site_obj, "street_address", "identity.site",
                            model.identity.site.street_address, result.report);
            read_opt_string(site_obj, "city", "identity.site",
                            model.identity.site.city, result.report);
            read_opt_string(site_obj, "postal_code", "identity.site",
                            model.identity.site.postal_code, result.report);
        } else {
            add_schema_issue(result.report, "IMP-SCH-011", "identity.site",
                             "missing required object");
        }

        model.identity.reference_frame.frame = geometry::CoordinateFrame::Building;
        if (const auto* rf_v = find_field(id_obj, "reference_frame");
            rf_v != nullptr && rf_v->is_object()) {
            const auto& rf = *rf_v->as_object();
            if (const auto* orig = find_field(rf, "world_origin");
                orig != nullptr && orig->is_object()) {
                model.identity.reference_frame.world_origin = geometry::WorldCoordinate{
                    parse_point3d(*orig->as_object(), "identity.reference_frame.world_origin",
                                  result.report)};
            }
            if (const auto* eo = find_field(rf, "elevation_offset_m");
                eo != nullptr && eo->is_number()) {
                model.identity.reference_frame.elevation_offset = units::Distance(*eo->as_number());
            }
        }

        if (const auto* prov_v = find_field(id_obj, "provenance");
            prov_v != nullptr && prov_v->is_object()) {
            const auto& prov = *prov_v->as_object();
            (void)read_req_string(prov, "source_id", "identity.provenance",
                                  model.identity.provenance.source_id, result.report);
            std::string pk;
            if (read_req_string(prov, "kind", "identity.provenance", pk, result.report)) {
                model.identity.provenance.kind = parse_provenance(pk);
            }
            std::uint64_t rev = 0U;
            if (read_req_uint64(prov, "map_revision", "identity.provenance", rev, result.report)) {
                model.identity.provenance.map_revision = rev;
            }
            model.identity.provenance.recorded_at =
                (time_provider_ != nullptr)
                    ? time_provider_->system_clock().now()
                    : time::Timestamp(0ULL, time::ClockDomain::System);
        } else {
            add_schema_issue(result.report, "IMP-SCH-012", "identity.provenance",
                             "missing required object");
        }
    }

    const domain::ids::BuildingId root_bid = model.identity.id;
    model.floors.building_id = root_bid;
    model.rooms.building_id = root_bid;
    model.infrastructure.building_id = root_bid;
    model.zones.building_id = root_bid;

    // Parse floors
    if (const auto* fl_v = find_field(*root, "floors"); fl_v != nullptr && fl_v->is_array()) {
        const auto& arr = *fl_v->as_array();
        for (std::size_t i = 0U; i < arr.size(); ++i) {
            const std::string p = "floors[" + std::to_string(i) + "]";
            const auto* obj = arr[i].as_object();
            if (obj == nullptr) {
                add_schema_issue(result.report, "IMP-SCH-020", p, "expected floor object");
                continue;
            }
            FloorModel fm;
            fm.building_id = root_bid;
            std::uint64_t fid = 0U;
            if (read_req_uint64(*obj, "id", p, fid, result.report)) {
                fm.id = domain::ids::FloorId(fid);
            }
            (void)read_req_int32(*obj, "order_index", p, fm.order_index, result.report);
            (void)read_req_string(*obj, "label", p, fm.label, result.report);
            std::string fk;
            if (read_req_string(*obj, "kind", p, fk, result.report)) {
                fm.kind = parse_floor_kind(fk);
            }
            double elev = 0.0;
            double h = 0.0;
            if (read_req_double(*obj, "elevation_m", p, elev, result.report)) {
                fm.elevation = units::Distance(elev);
            }
            if (read_req_double(*obj, "height_m", p, h, result.report)) {
                fm.height = units::Distance(h);
            }
            if (const auto* fp = find_field(*obj, "footprint"); fp != nullptr && fp->is_object()) {
                const auto& fp_obj = *fp->as_object();
                double ox = 0.0;
                double oy = 0.0;
                double w = 0.0;
                double d = 0.0;
                (void)read_req_double(fp_obj, "x", p + ".footprint", ox, result.report);
                (void)read_req_double(fp_obj, "y", p + ".footprint", oy, result.report);
                (void)read_req_double(fp_obj, "width_m", p + ".footprint", w, result.report);
                (void)read_req_double(fp_obj, "height_m", p + ".footprint", d, result.report);
                fm.footprint = geometry::Rectangle{
                    geometry::Point2D{ox, oy},
                    geometry::Size2D{units::Distance(w), units::Distance(d)}};
            } else {
                add_schema_issue(result.report, "IMP-SCH-021", p + ".footprint",
                                 "missing required object");
            }
            model.floors.floors.push_back(std::move(fm));
        }
    } else {
        add_schema_issue(result.report, "IMP-SCH-022", "floors", "missing required array");
    }
    model.floors.sort_deterministic();

    // Parse rooms
    if (const auto* rm_v = find_field(*root, "rooms"); rm_v != nullptr && rm_v->is_array()) {
        const auto& arr = *rm_v->as_array();
        for (std::size_t i = 0U; i < arr.size(); ++i) {
            const std::string p = "rooms[" + std::to_string(i) + "]";
            const auto* obj = arr[i].as_object();
            if (obj == nullptr) {
                add_schema_issue(result.report, "IMP-SCH-030", p, "expected room object");
                continue;
            }
            RoomModel rm;
            std::uint64_t rid = 0U;
            std::uint64_t fid = 0U;
            if (read_req_uint64(*obj, "id", p, rid, result.report)) {
                rm.id = domain::ids::RoomId(rid);
            }
            if (read_req_uint64(*obj, "floor_id", p, fid, result.report)) {
                rm.floor_id = domain::ids::FloorId(fid);
            }
            if (const auto* zv = find_field(*obj, "zone_id"); zv != nullptr && zv->is_number()) {
                rm.zone_id = domain::ids::ZoneId(static_cast<std::uint64_t>(*zv->as_number()));
            }
            (void)read_req_string(*obj, "label", p, rm.label, result.report);
            std::string rt;
            if (read_req_string(*obj, "type", p, rt, result.report)) {
                rm.type = parse_room_type(rt);
            }
            if (const auto* ch = find_field(*obj, "ceiling_height_m"); ch != nullptr && ch->is_number()) {
                rm.ceiling_height = units::Distance(*ch->as_number());
            }
            if (const auto* poly = find_field(*obj, "boundary"); poly != nullptr && poly->is_array()) {
                rm.boundary = parse_polygon(*poly->as_array(), p + ".boundary", result.report);
            } else {
                add_schema_issue(result.report, "IMP-SCH-031", p + ".boundary",
                                 "missing required polygon array");
            }
            model.rooms.rooms.push_back(std::move(rm));
        }
    }
    std::sort(model.rooms.rooms.begin(), model.rooms.rooms.end(),
              [](const RoomModel& a, const RoomModel& b) { return a.id < b.id; });

    // Parse zones (optional array)
    if (const auto* zn_v = find_field(*root, "zones"); zn_v != nullptr && zn_v->is_array()) {
        const auto& arr = *zn_v->as_array();
        for (std::size_t i = 0U; i < arr.size(); ++i) {
            const std::string p = "zones[" + std::to_string(i) + "]";
            const auto* obj = arr[i].as_object();
            if (obj == nullptr) {
                add_schema_issue(result.report, "IMP-SCH-040", p, "expected zone object");
                continue;
            }
            ZoneModel zm;
            zm.building_id = root_bid;
            std::uint64_t zid = 0U;
            std::uint64_t fid = 0U;
            if (read_req_uint64(*obj, "id", p, zid, result.report)) {
                zm.id = domain::ids::ZoneId(zid);
            }
            if (read_req_uint64(*obj, "floor_id", p, fid, result.report)) {
                zm.floor_id = domain::ids::FloorId(fid);
            }
            (void)read_req_string(*obj, "name", p, zm.name, result.report);
            std::string zc;
            if (read_req_string(*obj, "classification", p, zc, result.report)) {
                zm.classification = parse_zone_class(zc);
            }
            if (const auto* poly = find_field(*obj, "boundary"); poly != nullptr && poly->is_array()) {
                zm.boundary = parse_polygon(*poly->as_array(), p + ".boundary", result.report);
            }
            if (const auto* mr = find_field(*obj, "member_rooms"); mr != nullptr && mr->is_array()) {
                for (const auto& rv : *mr->as_array()) {
                    if (rv.is_number() && *rv.as_number() > 0.0) {
                        zm.member_rooms.emplace_back(static_cast<std::uint64_t>(*rv.as_number()));
                    }
                }
            }
            if (const auto* mc = find_field(*obj, "member_corridors"); mc != nullptr && mc->is_array()) {
                for (const auto& cv : *mc->as_array()) {
                    if (cv.is_number() && *cv.as_number() > 0.0) {
                        zm.member_corridors.emplace_back(static_cast<std::uint64_t>(*cv.as_number()));
                    }
                }
            }
            model.zones.zones.push_back(std::move(zm));
        }
    }
    std::sort(model.zones.zones.begin(), model.zones.zones.end(),
              [](const ZoneModel& a, const ZoneModel& b) { return a.id < b.id; });

    // Parse infrastructure (optional object)
    if (const auto* inf_v = find_field(*root, "infrastructure");
        inf_v != nullptr && inf_v->is_object()) {
        const auto& inf = *inf_v->as_object();

        if (const auto* cors = find_field(inf, "corridors"); cors != nullptr && cors->is_array()) {
            const auto& arr = *cors->as_array();
            for (std::size_t i = 0U; i < arr.size(); ++i) {
                const std::string p = "infrastructure.corridors[" + std::to_string(i) + "]";
                const auto* obj = arr[i].as_object();
                if (obj == nullptr) continue;
                CorridorModel c;
                std::uint64_t cid = 0U;
                std::uint64_t fid = 0U;
                double w = 0.0;
                if (read_req_uint64(*obj, "id", p, cid, result.report)) c.id = CorridorId(cid);
                if (read_req_uint64(*obj, "floor_id", p, fid, result.report)) c.floor_id = domain::ids::FloorId(fid);
                (void)read_req_string(*obj, "label", p, c.label, result.report);
                if (read_req_double(*obj, "width_m", p, w, result.report)) c.width = units::Distance(w);
                if (const auto* st = find_field(*obj, "start"); st != nullptr && st->is_object()) {
                    c.centerline.start = parse_point3d(*st->as_object(), p + ".start", result.report);
                }
                if (const auto* en = find_field(*obj, "end"); en != nullptr && en->is_object()) {
                    c.centerline.end = parse_point3d(*en->as_object(), p + ".end", result.report);
                }
                if (const auto* cr = find_field(*obj, "connected_rooms"); cr != nullptr && cr->is_array()) {
                    for (const auto& rv : *cr->as_array()) {
                        if (rv.is_number() && *rv.as_number() > 0.0) {
                            c.connected_rooms.emplace_back(static_cast<std::uint64_t>(*rv.as_number()));
                        }
                    }
                }
                model.infrastructure.corridors.push_back(std::move(c));
            }
        }

        if (const auto* stairs = find_field(inf, "staircases"); stairs != nullptr && stairs->is_array()) {
            const auto& arr = *stairs->as_array();
            for (std::size_t i = 0U; i < arr.size(); ++i) {
                const std::string p = "infrastructure.staircases[" + std::to_string(i) + "]";
                const auto* obj = arr[i].as_object();
                if (obj == nullptr) continue;
                StaircaseModel s;
                s.building_id = root_bid;
                std::uint64_t sid = 0U;
                double w = 0.0;
                if (read_req_uint64(*obj, "id", p, sid, result.report)) s.id = domain::ids::StairId(sid);
                (void)read_req_string(*obj, "label", p, s.label, result.report);
                if (read_req_double(*obj, "width_m", p, w, result.report)) s.width = units::Distance(w);
                if (const auto* pos = find_field(*obj, "position"); pos != nullptr && pos->is_object()) {
                    s.position = parse_point2d(*pos->as_object(), p + ".position", result.report);
                }
                (void)read_opt_bool(*obj, "enclosed", p, true, s.enclosed, result.report);
                if (const auto* cf = find_field(*obj, "connected_floors"); cf != nullptr && cf->is_array()) {
                    for (const auto& fv : *cf->as_array()) {
                        if (fv.is_number() && *fv.as_number() > 0.0) {
                            s.connected_floors.emplace_back(static_cast<std::uint64_t>(*fv.as_number()));
                        }
                    }
                }
                model.infrastructure.staircases.push_back(std::move(s));
            }
        }

        if (const auto* elevs = find_field(inf, "elevators"); elevs != nullptr && elevs->is_array()) {
            const auto& arr = *elevs->as_array();
            for (std::size_t i = 0U; i < arr.size(); ++i) {
                const std::string p = "infrastructure.elevators[" + std::to_string(i) + "]";
                const auto* obj = arr[i].as_object();
                if (obj == nullptr) continue;
                ElevatorModel e;
                e.building_id = root_bid;
                std::uint64_t eid = 0U;
                double cw = 0.0;
                double ch = 0.0;
                if (read_req_uint64(*obj, "id", p, eid, result.report)) e.id = domain::ids::ElevatorId(eid);
                (void)read_req_string(*obj, "label", p, e.label, result.report);
                if (read_req_double(*obj, "cab_width_m", p, cw, result.report) &&
                    read_req_double(*obj, "cab_height_m", p, ch, result.report)) {
                    e.cab_size = geometry::Size2D{units::Distance(cw), units::Distance(ch)};
                }
                if (const auto* pos = find_field(*obj, "position"); pos != nullptr && pos->is_object()) {
                    e.position = parse_point2d(*pos->as_object(), p + ".position", result.report);
                }
                (void)read_opt_bool(*obj, "firefighter_service_capable", p, false,
                                    e.firefighter_service_capable, result.report);
                if (const auto* sf = find_field(*obj, "served_floors"); sf != nullptr && sf->is_array()) {
                    for (const auto& fv : *sf->as_array()) {
                        if (fv.is_number() && *fv.as_number() > 0.0) {
                            e.served_floors.emplace_back(static_cast<std::uint64_t>(*fv.as_number()));
                        }
                    }
                }
                model.infrastructure.elevators.push_back(std::move(e));
            }
        }

        if (const auto* exits = find_field(inf, "exits"); exits != nullptr && exits->is_array()) {
            const auto& arr = *exits->as_array();
            for (std::size_t i = 0U; i < arr.size(); ++i) {
                const std::string p = "infrastructure.exits[" + std::to_string(i) + "]";
                const auto* obj = arr[i].as_object();
                if (obj == nullptr) continue;
                ExitModel ex;
                std::uint64_t xid = 0U;
                std::uint64_t fid = 0U;
                double w = 0.0;
                if (read_req_uint64(*obj, "id", p, xid, result.report)) ex.id = domain::ids::ExitId(xid);
                if (read_req_uint64(*obj, "floor_id", p, fid, result.report)) ex.floor_id = domain::ids::FloorId(fid);
                (void)read_req_string(*obj, "label", p, ex.label, result.report);
                if (read_req_double(*obj, "width_m", p, w, result.report)) ex.width = units::Distance(w);
                if (const auto* pos = find_field(*obj, "position"); pos != nullptr && pos->is_object()) {
                    ex.position = parse_point2d(*pos->as_object(), p + ".position", result.report);
                }
                if (const auto* cs = find_field(*obj, "connected_space"); cs != nullptr && cs->is_object()) {
                    ex.connected_space = parse_space_ref(*cs->as_object(), p + ".connected_space", result.report);
                }
                (void)read_opt_bool(*obj, "leads_exterior", p, true, ex.leads_exterior, result.report);
                model.infrastructure.exits.push_back(std::move(ex));
            }
        }

        if (const auto* doors = find_field(inf, "doors"); doors != nullptr && doors->is_array()) {
            const auto& arr = *doors->as_array();
            for (std::size_t i = 0U; i < arr.size(); ++i) {
                const std::string p = "infrastructure.doors[" + std::to_string(i) + "]";
                const auto* obj = arr[i].as_object();
                if (obj == nullptr) continue;
                DoorModel d;
                std::uint64_t did = 0U;
                std::uint64_t fid = 0U;
                double w = 0.0;
                if (read_req_uint64(*obj, "id", p, did, result.report)) d.id = DoorId(did);
                if (read_req_uint64(*obj, "floor_id", p, fid, result.report)) d.floor_id = domain::ids::FloorId(fid);
                (void)read_req_string(*obj, "label", p, d.label, result.report);
                if (read_req_double(*obj, "width_m", p, w, result.report)) d.width = units::Distance(w);
                if (const auto* pos = find_field(*obj, "position"); pos != nullptr && pos->is_object()) {
                    d.position = parse_point2d(*pos->as_object(), p + ".position", result.report);
                }
                if (const auto* sa = find_field(*obj, "space_a"); sa != nullptr && sa->is_object()) {
                    d.space_a = parse_space_ref(*sa->as_object(), p + ".space_a", result.report);
                }
                if (const auto* sb = find_field(*obj, "space_b"); sb != nullptr && sb->is_object()) {
                    d.space_b = parse_space_ref(*sb->as_object(), p + ".space_b", result.report);
                }
                (void)read_opt_bool(*obj, "fire_rated", p, false, d.fire_rated, result.report);
                model.infrastructure.doors.push_back(std::move(d));
            }
        }

        if (const auto* wins = find_field(inf, "windows"); wins != nullptr && wins->is_array()) {
            const auto& arr = *wins->as_array();
            for (std::size_t i = 0U; i < arr.size(); ++i) {
                const std::string p = "infrastructure.windows[" + std::to_string(i) + "]";
                const auto* obj = arr[i].as_object();
                if (obj == nullptr) continue;
                WindowModel w;
                std::uint64_t wid = 0U;
                std::uint64_t fid = 0U;
                std::uint64_t rid = 0U;
                double width = 0.0;
                double sill = 0.0;
                if (read_req_uint64(*obj, "id", p, wid, result.report)) w.id = WindowId(wid);
                if (read_req_uint64(*obj, "floor_id", p, fid, result.report)) w.floor_id = domain::ids::FloorId(fid);
                if (read_req_uint64(*obj, "room_id", p, rid, result.report)) w.room_id = domain::ids::RoomId(rid);
                if (read_req_double(*obj, "width_m", p, width, result.report)) w.width = units::Distance(width);
                if (read_req_double(*obj, "sill_height_m", p, sill, result.report)) w.sill_height = units::Distance(sill);
                if (const auto* pos = find_field(*obj, "position"); pos != nullptr && pos->is_object()) {
                    w.position = parse_point2d(*pos->as_object(), p + ".position", result.report);
                }
                (void)read_opt_bool(*obj, "egress_capable", p, false, w.egress_capable, result.report);
                model.infrastructure.windows.push_back(std::move(w));
            }
        }
    }

    // Record counts before validation so statistics reflect parsed input
    result.report.statistics.floors_imported = model.floors.floors.size();
    result.report.statistics.rooms_imported = model.rooms.rooms.size();
    result.report.statistics.corridors_imported = model.infrastructure.corridors.size();
    result.report.statistics.doors_imported = model.infrastructure.doors.size();
    result.report.statistics.windows_imported = model.infrastructure.windows.size();
    result.report.statistics.staircases_imported = model.infrastructure.staircases.size();
    result.report.statistics.elevators_imported = model.infrastructure.elevators.size();
    result.report.statistics.exits_imported = model.infrastructure.exits.size();
    result.report.statistics.zones_imported = model.zones.zones.size();

    if (result.report.statistics.error_count > 0U) {
        finish_timing();
        return result;
    }

    // Stage 3-5: Domain, Geometry & Graph Validation -> Digital Model Construction
    const ImportValidator import_validator;
    const StaticValidationReport val_rep = import_validator.validate_model(
        model, validation::ValidationContext{"BuildingImporter", source_name});

    for (const auto& issue : val_rep.issues) {
        result.report.issues.push_back(issue);
        if (issue.severity == DiagnosticSeverity::Error) {
            ++result.report.statistics.error_count;
        } else {
            ++result.report.statistics.warning_count;
        }
    }

    if (!val_rep.is_valid()) {
        finish_timing();
        return result;
    }

    const auto dm_res = StaticBuildingDigitalModelFactory::create(
        model, validation::ValidationContext{"BuildingImporter", source_name});
    if (!dm_res.ok()) {
        add_schema_issue(result.report, "IMP-DM-001", "digital_model", dm_res.status().message);
        finish_timing();
        return result;
    }

    result.report.statistics.graph_nodes = dm_res.value().graph().node_count();
    result.report.statistics.graph_edges = dm_res.value().graph().edge_count();
    result.digital_model = dm_res.value();
    result.success = true;
    finish_timing();
    return result;
}

BuildingImportResult BuildingImporter::import_json_file(const std::string& file_path) const {
    const std::filesystem::path normalized_path(file_path);
    std::ifstream ifs(normalized_path);
    if (!ifs.is_open()) {
        BuildingImportResult res;
        res.success = false;
        res.report.source_name = normalized_path.generic_string();
        res.report.format = ImportFormat::Json;
        add_schema_issue(res.report, "IMP-IO-001", normalized_path.generic_string(),
                         "unable to open building JSON file");
        return res;
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return import_json_string(oss.str(), normalized_path.generic_string());
}

BuildingImportResult BuildingImporter::import_with_format(ImportFormat format,
                                                          const std::string& content,
                                                          const std::string& source_name) const {
    switch (format) {
        case ImportFormat::Json:
            return import_json_string(content, source_name);
        case ImportFormat::Ifc:
            return IfcImporterPlaceholder{}.import_from_string(content, source_name);
        case ImportFormat::Bim:
            return BimImporterPlaceholder{}.import_from_string(content, source_name);
        case ImportFormat::Cad:
            return CadImporterPlaceholder{}.import_from_string(content, source_name);
        case ImportFormat::Dxf:
            return DxfImporterPlaceholder{}.import_from_string(content, source_name);
    }
    return make_unsupported_placeholder(format, "Unknown", source_name);
}

StaticBuildingDigitalModel BuildingImporter::import_json_file_or_throw(
    const std::string& file_path) const {
    BuildingImportResult res = import_json_file(file_path);
    if (!res.success || !res.digital_model.has_value()) {
        errors::ErrorContext ctx;
        ctx.category = errors::ErrorCategory::Configuration;
        ctx.severity = errors::ErrorSeverity::Critical;
        ctx.recovery = errors::RecoveryStrategy::FailClosed;
        ctx.component = "BuildingImporter";
        ctx.operation = "import_json_file_or_throw";
        ctx.detail = res.report.issues.empty() ? "Import failed" : res.report.issues.front().message;
        ctx.occurred_at = (time_provider_ != nullptr) ? time_provider_->system_clock().now()
                                                      : time::Timestamp{};
        throw ImportException(std::move(ctx), std::move(res.report));
    }
    return res.digital_model.value();
}

core::Result<std::unique_ptr<WorldStateManager>> BuildingImporter::import_into_world_manager(
    const std::string& file_path,
    time::Duration freshness_limit,
    const time::TimeProvider& time_provider,
    events::EventDispatcher* dispatcher) const {
    BuildingImportResult res = import_json_file(file_path);
    if (!res.success || !res.digital_model.has_value()) {
        const std::string msg =
            res.report.issues.empty() ? "Building import failed" : res.report.issues.front().message;
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed, msg);
    }
    return std::make_unique<WorldStateManager>(
        std::move(res.digital_model.value()), freshness_limit, time_provider, dispatcher);
}

} // namespace firevision::building_state
