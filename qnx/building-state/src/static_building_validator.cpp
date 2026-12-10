#include "firevision/building_state/static_building_validator.hpp"

#include <algorithm>
#include <map>
#include <sstream>

namespace firevision::building_state {

namespace {

void collect_subreport(const validation::ValidationReport& sub,
                       const std::string& code_prefix,
                       const std::string& component,
                       StaticValidationReport& out) {
    std::size_t err_idx = 0U;
    for (const auto& r : sub.results()) {
        out.raw_report.add(r);
        if (!r.valid) {
            ++err_idx;
            out.issues.push_back(StaticValidationIssue{
                code_prefix + "-" + std::to_string(err_idx),
                DiagnosticSeverity::Error,
                component,
                r.rule_name,
                r.message});
        }
    }
}

void add_cross_check(StaticValidationReport& out,
                     bool ok,
                     const std::string& code,
                     const std::string& rule_name,
                     const std::string& message,
                     DiagnosticSeverity severity = DiagnosticSeverity::Error) {
    if (severity == DiagnosticSeverity::Error) {
        out.raw_report.add(validation::ValidationResult{ok, rule_name, ok ? "ok" : message});
    }
    if (!ok) {
        out.issues.push_back(StaticValidationIssue{
            code, severity, "StaticBuildingCrossCheck", rule_name, message});
    }
}

} // namespace

bool StaticValidationReport::is_valid() const noexcept {
    return raw_report.is_valid() && error_count() == 0U;
}

std::size_t StaticValidationReport::error_count() const noexcept {
    std::size_t count = 0U;
    for (const auto& issue : issues) {
        if (issue.severity == DiagnosticSeverity::Error) {
            ++count;
        }
    }
    return count;
}

std::size_t StaticValidationReport::warning_count() const noexcept {
    std::size_t count = 0U;
    for (const auto& issue : issues) {
        if (issue.severity == DiagnosticSeverity::Warning) {
            ++count;
        }
    }
    return count;
}

std::string StaticValidationReport::format_errors() const {
    std::ostringstream oss;
    std::size_t idx = 0U;
    for (const auto& issue : issues) {
        if (issue.severity != DiagnosticSeverity::Error) {
            continue;
        }
        if (idx > 0U) {
            oss << '\n';
        }
        oss << "  [" << ++idx << "] code=" << issue.code << " | component=" << issue.component
            << " | rule=" << issue.rule << " | " << issue.message;
    }
    return oss.str();
}

void StaticValidationReport::throw_if_invalid() const {
    if (!is_valid()) {
        throw validation::ValidationException(raw_report);
    }
}

StaticValidationReport StaticBuildingValidator::validate(
    const StaticBuildingModel& model,
    const validation::ValidationContext& context) const {
    StaticValidationReport out;

    // 1. Compose existing per-module validators (do not short-circuit).
    const BuildingIdentityValidator id_val;
    collect_subreport(id_val.validate(model.identity, context), "BSM-ID",
                      "BuildingIdentity", out);

    const FloorCollectionValidator fl_val;
    collect_subreport(fl_val.validate(model.floors, context), "BSM-FL",
                      "FloorCollection", out);

    const RoomCollectionValidator rm_val(&model.floors);
    collect_subreport(rm_val.validate(model.rooms, context), "BSM-RM",
                      "RoomCollection", out);

    const InfrastructureValidator in_val(&model.floors, &model.rooms);
    collect_subreport(in_val.validate(model.infrastructure, context), "BSM-IN",
                      "InfrastructureCollection", out);

    const ZoneCollectionValidator zn_val(&model.floors, &model.rooms, &model.infrastructure);
    collect_subreport(zn_val.validate(model.zones, context), "BSM-ZN",
                      "ZoneCollection", out);

    // 2. Whole-building cross-entity invariants.
    const domain::ids::BuildingId root_id = model.identity.id;
    const bool ids_match =
        model.floors.building_id == root_id && model.rooms.building_id == root_id &&
        model.infrastructure.building_id == root_id && model.zones.building_id == root_id;
    add_cross_check(
        out,
        ids_match,
        "BSM-X-001",
        "AllCollectionsMatchBuildingId",
        ids_match ? "ok"
                  : ("building_id mismatch: expected identity.id=" + std::to_string(root_id.value()) +
                     " actual=[floors.building_id=" + std::to_string(model.floors.building_id.value()) +
                     ", rooms.building_id=" + std::to_string(model.rooms.building_id.value()) +
                     ", infrastructure.building_id=" +
                     std::to_string(model.infrastructure.building_id.value()) +
                     ", zones.building_id=" + std::to_string(model.zones.building_id.value()) + "]"));

    const bool floor_count_matches =
        model.identity.declared_floor_count == model.floors.floors.size();
    add_cross_check(
        out,
        floor_count_matches,
        "BSM-X-002",
        "DeclaredFloorCountMatchesFloors",
        floor_count_matches
            ? "ok"
            : ("path=identity.declared_floor_count | expected=" +
               std::to_string(model.floors.floors.size()) + " (floors.floors.size()) | actual=" +
               std::to_string(model.identity.declared_floor_count)));

    // Ordered floors must have strictly increasing elevation.
    if (model.floors.floors.size() >= 2U) {
        std::vector<const FloorModel*> ordered;
        ordered.reserve(model.floors.floors.size());
        for (const auto& fl : model.floors.floors) {
            ordered.push_back(&fl);
        }
        std::sort(ordered.begin(), ordered.end(),
                  [](const FloorModel* a, const FloorModel* b) {
                      return a->order_index < b->order_index;
                  });
        for (std::size_t i = 1U; i < ordered.size(); ++i) {
            const bool strictly_higher =
                ordered[i]->elevation.value() > ordered[i - 1U]->elevation.value();
            add_cross_check(
                out,
                strictly_higher,
                "BSM-X-003-" + std::to_string(i),
                "FloorElevationMonotonic",
                strictly_higher
                    ? "ok"
                    : ("path=floors[order=" + std::to_string(ordered[i]->order_index) +
                       ", id=" + std::to_string(ordered[i]->id.value()) +
                       "].elevation_m | expected > " +
                       std::to_string(ordered[i - 1U]->elevation.value()) + " (prev floor id=" +
                       std::to_string(ordered[i - 1U]->id.value()) + ") | actual=" +
                       std::to_string(ordered[i]->elevation.value())));
        }
    }

    // Non-zero RoomModel::zone_id must refer to an existing Zone on the same floor.
    std::map<domain::ids::ZoneId, domain::ids::FloorId> zone_floors;
    for (const auto& z : model.zones.zones) {
        zone_floors[z.id] = z.floor_id;
    }
    for (std::size_t i = 0U; i < model.rooms.rooms.size(); ++i) {
        const auto& rm = model.rooms.rooms[i];
        if (rm.zone_id.is_valid()) {
            const auto it = zone_floors.find(rm.zone_id);
            const bool ok = (it != zone_floors.end()) && (it->second == rm.floor_id);
            add_cross_check(
                out, ok, "BSM-X-004-" + std::to_string(i),
                "RoomZoneReferenceValid",
                ok ? "ok"
                   : ("path=rooms[" + std::to_string(i) + "] (id=" +
                      std::to_string(rm.id.value()) + ", floor_id=" +
                      std::to_string(rm.floor_id.value()) + ").zone_id | expected valid zone on floor_id=" +
                      std::to_string(rm.floor_id.value()) + " | actual zone_id=" +
                      std::to_string(rm.zone_id.value()) +
                      (it == zone_floors.end()
                           ? " (zone not found)"
                           : (" (belongs to floor_id=" + std::to_string(it->second.value()) + ")"))));
        }
    }

    // Every building should have at least one static Exit (advisory warning if absent, or error if exits empty?
    // Keep exits optional in isolated room/floor tests as Warning, unless policy requires it).
    add_cross_check(
        out,
        !model.infrastructure.exits.empty(),
        "BSM-W-001",
        "BuildingHasStaticExit",
        "Static building model contains no modeled exits",
        DiagnosticSeverity::Warning);

    // 3. Static BuildingGraph consistency check.
    const auto graph_res =
        BuildingGraphBuilder::build(model.floors, model.rooms, model.infrastructure);
    add_cross_check(
        out,
        graph_res.ok(),
        "BSM-X-005",
        "BuildingGraphConsistent",
        graph_res.ok() ? "ok" : graph_res.status().message);

    // Deterministic ordering of issues by (severity desc, code, component, rule).
    std::sort(out.issues.begin(), out.issues.end(),
              [](const StaticValidationIssue& a, const StaticValidationIssue& b) {
                  if (a.severity != b.severity) {
                      return static_cast<std::uint8_t>(a.severity) >
                             static_cast<std::uint8_t>(b.severity);
                  }
                  if (a.code != b.code) {
                      return a.code < b.code;
                  }
                  return a.rule < b.rule;
              });

    return out;
}

} // namespace firevision::building_state
