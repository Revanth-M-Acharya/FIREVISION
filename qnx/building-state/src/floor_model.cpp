#include "firevision/building_state/floor_model.hpp"

#include <algorithm>
#include <cmath>
#include <set>

#include "binary_codec_helpers.hpp"

namespace firevision::building_state {

namespace {

bool is_finite_rectangle(const geometry::Rectangle& rect) noexcept {
    return std::isfinite(rect.origin.x) && std::isfinite(rect.origin.y) &&
           std::isfinite(rect.size.width.value()) && std::isfinite(rect.size.height.value()) &&
           rect.size.width.value() > 0.0 && rect.size.height.value() > 0.0;
}

} // namespace

FloorCollection::FloorCollection(const FloorCollection& other) : building_id(other.building_id) {
    detail::copy_vector_bounded(floors, other.floors);
}

FloorCollection& FloorCollection::operator=(const FloorCollection& other) {
    if (this == &other) {
        return *this;
    }
    FloorCollection copy(other);
    *this = std::move(copy);
    return *this;
}

void FloorCollection::sort_deterministic() {
    std::sort(floors.begin(), floors.end(), [](const FloorModel& a, const FloorModel& b) {
        if (a.order_index != b.order_index) {
            return a.order_index < b.order_index;
        }
        return a.id < b.id;
    });
}

void FloorCollectionValidator::add_rule(
    const validation::ValidationRule<FloorCollection>& rule) {
    custom_rules_.push_back(&rule);
}

validation::ValidationReport FloorCollectionValidator::validate(
    const FloorCollection& subject,
    const validation::ValidationContext& context) const {
    validation::ValidationReport report;

    report.add(validation::ValidationResult{
        subject.building_id.is_valid(), "BuildingIdValid",
        subject.building_id.is_valid() ? "ok" : "FloorCollection building_id must be valid"});

    const bool count_ok =
        !subject.floors.empty() && subject.floors.size() <= kMaxFloorsPerBuilding;
    report.add(validation::ValidationResult{
        count_ok, "FloorCountBounded",
        count_ok ? "ok" : "FloorCollection must contain 1..256 floors"});

    std::set<domain::ids::FloorId> seen_ids;
    std::set<std::int32_t> seen_orders;

    for (std::size_t i = 0U; i < subject.floors.size(); ++i) {
        const FloorModel& fl = subject.floors[i];
        const std::string idx = std::to_string(i);
        const std::string fpath = "path=floors[" + idx + "] (id=" + std::to_string(fl.id.value()) + ")";

        const bool id_ok = fl.id.is_valid() && seen_ids.insert(fl.id).second;
        report.add(validation::ValidationResult{
            id_ok, "FloorIdUnique[" + idx + "]",
            id_ok ? "ok" : (fpath + ".id | expected non-zero unique FloorId | actual=" + std::to_string(fl.id.value()))});

        const bool member_ok = fl.building_id == subject.building_id;
        report.add(validation::ValidationResult{
            member_ok, "FloorBuildingMembership[" + idx + "]",
            member_ok ? "ok"
                      : (fpath + ".building_id | expected=" + std::to_string(subject.building_id.value()) +
                         " | actual=" + std::to_string(fl.building_id.value()))});

        const bool order_ok = seen_orders.insert(fl.order_index).second;
        report.add(validation::ValidationResult{
            order_ok, "FloorOrderUnique[" + idx + "]",
            order_ok ? "ok"
                     : (fpath + ".order_index | expected unique order_index | duplicate=" +
                        std::to_string(fl.order_index))});

        const bool label_ok = !fl.label.empty() && fl.label.size() <= kMaxFloorLabelBytes;
        report.add(validation::ValidationResult{
            label_ok, "FloorLabelValid[" + idx + "]",
            label_ok ? "ok"
                     : (fpath + ".label | expected length in [1, 32] | actual length=" +
                        std::to_string(fl.label.size()))});

        const bool kind_ok = fl.kind != FloorKind::Unspecified;
        report.add(validation::ValidationResult{
            kind_ok, "FloorKindSpecified[" + idx + "]",
            kind_ok ? "ok" : (fpath + ".kind | expected != Unspecified | actual=Unspecified")});

        const bool elev_ok = std::isfinite(fl.elevation.value()) &&
                             std::isfinite(fl.height.value()) && fl.height.value() > 0.0;
        report.add(validation::ValidationResult{
            elev_ok, "FloorElevationAndHeightValid[" + idx + "]",
            elev_ok ? "ok"
                    : (fpath + ".elevation_m/height_m | expected finite elevation & height_m > 0 | actual elevation_m=" +
                       std::to_string(fl.elevation.value()) + ", height_m=" +
                       std::to_string(fl.height.value()))});

        const bool geom_ok = is_finite_rectangle(fl.footprint);
        report.add(validation::ValidationResult{
            geom_ok, "FloorFootprintValid[" + idx + "]",
            geom_ok ? "ok"
                    : (fpath + ".footprint | expected finite origin and width_m > 0, height_m > 0 | actual w=" +
                       std::to_string(fl.footprint.size.width.value()) + ", h=" +
                       std::to_string(fl.footprint.size.height.value()))});
    }

    for (const auto* rule : custom_rules_) {
        if (rule != nullptr) {
            report.add(rule->evaluate(subject, context));
        }
    }

    return report;
}

std::vector<std::uint8_t> FloorCollectionSerializer::serialize_bytes(
    const serialization::Serializable& obj) const {
    const auto* col = dynamic_cast<const FloorCollection*>(&obj);
    if (col == nullptr || col->floors.size() > kMaxFloorsPerBuilding) {
        return {};
    }

    std::vector<std::uint8_t> out;
    out.reserve(64U + col->floors.size() * 96U);

    detail::append_pod(out, kFloorCollectionMagic);
    const auto ver = col->schema_version();
    detail::append_pod(out, ver.major);
    detail::append_pod(out, ver.minor);
    detail::append_pod(out, ver.patch);

    const std::uint64_t b_id = col->building_id.value();
    detail::append_pod(out, b_id);

    const auto count = static_cast<std::uint32_t>(col->floors.size());
    detail::append_pod(out, count);

    for (const auto& fl : col->floors) {
        const std::uint64_t f_id = fl.id.value();
        const std::uint64_t fb_id = fl.building_id.value();
        detail::append_pod(out, f_id);
        detail::append_pod(out, fb_id);
        detail::append_pod(out, fl.order_index);
        if (!detail::append_bounded_string(out, fl.label, kMaxFloorLabelBytes)) {
            return {};
        }
        const auto kind_raw = static_cast<std::uint8_t>(fl.kind);
        detail::append_pod(out, kind_raw);
        const double elev = fl.elevation.value();
        const double h = fl.height.value();
        detail::append_pod(out, elev);
        detail::append_pod(out, h);
        detail::append_pod(out, fl.footprint.origin.x);
        detail::append_pod(out, fl.footprint.origin.y);
        const double w = fl.footprint.size.width.value();
        const double d = fl.footprint.size.height.value();
        detail::append_pod(out, w);
        detail::append_pod(out, d);
    }

    return out;
}

bool FloorCollectionSerializer::deserialize_bytes(const std::vector<std::uint8_t>& data,
                                                  serialization::Serializable& out_obj) const {
    auto* col = dynamic_cast<FloorCollection*>(&out_obj);
    if (col == nullptr) {
        return false;
    }

    std::size_t offset = 0U;
    std::uint32_t magic = 0U;
    serialization::ContractVersion ver{};
    if (!detail::read_pod(data, offset, magic) || magic != kFloorCollectionMagic) {
        return false;
    }
    if (!detail::read_pod(data, offset, ver.major) ||
        !detail::read_pod(data, offset, ver.minor) ||
        !detail::read_pod(data, offset, ver.patch)) {
        return false;
    }
    if (!ver.is_forward_compatible_with(kFloorCollectionContractVersion)) {
        return false;
    }

    FloorCollection parsed;
    std::uint64_t b_id = 0U;
    std::uint32_t count = 0U;
    if (!detail::read_pod(data, offset, b_id) || !detail::read_pod(data, offset, count) ||
        count > kMaxFloorsPerBuilding) {
        return false;
    }
    parsed.building_id = domain::ids::BuildingId(b_id);
    parsed.floors.reserve(count);

    for (std::uint32_t i = 0U; i < count; ++i) {
        FloorModel fl;
        std::uint64_t f_id = 0U;
        std::uint64_t fb_id = 0U;
        std::uint8_t kind_raw = 0U;
        double elev = 0.0;
        double h = 0.0;
        double ox = 0.0;
        double oy = 0.0;
        double w = 0.0;
        double d = 0.0;

        if (!detail::read_pod(data, offset, f_id) || !detail::read_pod(data, offset, fb_id) ||
            !detail::read_pod(data, offset, fl.order_index) ||
            !detail::read_bounded_string(data, offset, fl.label, kMaxFloorLabelBytes) ||
            !detail::read_pod(data, offset, kind_raw) ||
            kind_raw > static_cast<std::uint8_t>(FloorKind::Roof) ||
            !detail::read_pod(data, offset, elev) || !detail::read_pod(data, offset, h) ||
            !detail::read_pod(data, offset, ox) || !detail::read_pod(data, offset, oy) ||
            !detail::read_pod(data, offset, w) || !detail::read_pod(data, offset, d)) {
            return false;
        }

        fl.id = domain::ids::FloorId(f_id);
        fl.building_id = domain::ids::BuildingId(fb_id);
        fl.kind = static_cast<FloorKind>(kind_raw);
        fl.elevation = units::Distance(elev);
        fl.height = units::Distance(h);
        fl.footprint = geometry::Rectangle{geometry::Point2D{ox, oy},
                                           geometry::Size2D{units::Distance(w), units::Distance(d)}};
        parsed.floors.push_back(std::move(fl));
    }

    if (ver.minor == kFloorCollectionContractVersion.minor && offset != data.size()) {
        return false;
    }

    *col = std::move(parsed);
    return true;
}

} // namespace firevision::building_state
