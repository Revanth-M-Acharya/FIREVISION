#include "firevision/building_state/room_model.hpp"

#include <cmath>
#include <map>
#include <set>

#include "binary_codec_helpers.hpp"

namespace firevision::building_state {

namespace {

inline constexpr double kMinPolygonAreaSqM = 1e-6;

bool is_finite_point2d(const geometry::Point2D& pt) noexcept {
    return std::isfinite(pt.x) && std::isfinite(pt.y);
}

bool point_in_rectangle(const geometry::Point2D& pt, const geometry::Rectangle& rect) noexcept {
    const double min_x = rect.origin.x;
    const double min_y = rect.origin.y;
    const double max_x = min_x + rect.size.width.value();
    const double max_y = min_y + rect.size.height.value();
    return pt.x >= min_x && pt.x <= max_x && pt.y >= min_y && pt.y <= max_y;
}

} // namespace

units::Area RoomModel::compute_area() const noexcept {
    if (boundary.vertices.size() < 3U) {
        return units::Area(0.0);
    }
    double signed_twice_area = 0.0;
    const std::size_t n = boundary.vertices.size();
    for (std::size_t i = 0U; i < n; ++i) {
        const geometry::Point2D& p1 = boundary.vertices[i];
        const geometry::Point2D& p2 = boundary.vertices[(i + 1U) % n];
        if (!is_finite_point2d(p1) || !is_finite_point2d(p2)) {
            return units::Area(0.0);
        }
        signed_twice_area += (p1.x * p2.y) - (p2.x * p1.y);
    }
    return units::Area(std::abs(signed_twice_area) * 0.5);
}

std::vector<RoomModel> RoomCollection::rooms_on_floor(domain::ids::FloorId floor_id) const {
    std::vector<RoomModel> result;
    for (const auto& rm : rooms) {
        if (rm.floor_id == floor_id) {
            result.push_back(rm);
        }
    }
    return result;
}

RoomCollection::RoomCollection(const RoomCollection& other) : building_id(other.building_id) {
    const std::size_t n = other.rooms.size();
    constexpr std::size_t kMaxSafe =
        static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()) / sizeof(RoomModel);
    if (n == 0U || n > kMaxSafe) {
        return;
    }
    rooms.reserve(n);
    for (std::size_t i = 0U; i < n; ++i) {
        const RoomModel& src = other.rooms[i];
        rooms.emplace_back();
        RoomModel& dst = rooms.back();
        dst.id = src.id;
        dst.floor_id = src.floor_id;
        dst.zone_id = src.zone_id;
        dst.label = src.label;
        dst.type = src.type;
        detail::copy_vector_bounded(dst.boundary.vertices, src.boundary.vertices);
        dst.ceiling_height = src.ceiling_height;
    }
}

RoomCollection& RoomCollection::operator=(const RoomCollection& other) {
    if (this == &other) {
        return *this;
    }
    RoomCollection copy(other);
    *this = std::move(copy);
    return *this;
}

RoomCollectionValidator::RoomCollectionValidator(const FloorCollection* floors) noexcept
    : floors_(floors) {}

void RoomCollectionValidator::add_rule(const validation::ValidationRule<RoomCollection>& rule) {
    custom_rules_.push_back(&rule);
}

validation::ValidationReport RoomCollectionValidator::validate(
    const RoomCollection& subject,
    const validation::ValidationContext& context) const {
    validation::ValidationReport report;

    report.add(validation::ValidationResult{
        subject.building_id.is_valid(), "BuildingIdValid",
        subject.building_id.is_valid() ? "ok" : "RoomCollection building_id must be valid"});

    const bool count_ok = subject.rooms.size() <= kMaxRoomsPerCollection;
    report.add(validation::ValidationResult{
        count_ok, "RoomCountBounded",
        count_ok ? "ok" : "RoomCollection exceeds kMaxRoomsPerCollection"});

    std::map<domain::ids::FloorId, const FloorModel*> floor_map;
    if (floors_ != nullptr) {
        const bool bld_match = floors_->building_id == subject.building_id;
        report.add(validation::ValidationResult{
            bld_match, "FloorsBuildingMatch",
            bld_match ? "ok" : "FloorCollection building_id does not match RoomCollection"});
        for (const auto& fl : floors_->floors) {
            floor_map[fl.id] = &fl;
        }
    }

    std::set<domain::ids::RoomId> seen_ids;
    for (std::size_t i = 0U; i < subject.rooms.size(); ++i) {
        const RoomModel& rm = subject.rooms[i];
        const std::string idx = std::to_string(i);
        const std::string rpath =
            "path=rooms[" + idx + "] (id=" + std::to_string(rm.id.value()) + ")";

        const bool id_ok = rm.id.is_valid() && seen_ids.insert(rm.id).second;
        report.add(validation::ValidationResult{
            id_ok, "RoomIdUnique[" + idx + "]",
            id_ok ? "ok" : (rpath + ".id | expected valid unique RoomId | actual=" + std::to_string(rm.id.value()))});

        const bool floor_id_ok = rm.floor_id.is_valid();
        report.add(validation::ValidationResult{
            floor_id_ok, "RoomFloorIdValid[" + idx + "]",
            floor_id_ok ? "ok" : (rpath + ".floor_id | expected non-zero | actual=0")});

        const bool label_ok = !rm.label.empty() && rm.label.size() <= kMaxRoomLabelBytes;
        report.add(validation::ValidationResult{
            label_ok, "RoomLabelValid[" + idx + "]",
            label_ok ? "ok"
                     : (rpath + ".label | expected length in [1, 64] | actual length=" +
                        std::to_string(rm.label.size()))});

        const bool type_ok = rm.type != RoomType::Unspecified;
        report.add(validation::ValidationResult{
            type_ok, "RoomTypeSpecified[" + idx + "]",
            type_ok ? "ok" : (rpath + ".type | expected != Unspecified | actual=Unspecified")});

        const bool height_ok = std::isfinite(rm.ceiling_height.value()) &&
                               rm.ceiling_height.value() >= 0.0;
        report.add(validation::ValidationResult{
            height_ok, "RoomCeilingHeightValid[" + idx + "]",
            height_ok ? "ok"
                      : (rpath + ".ceiling_height_m | expected finite >= 0 | actual=" +
                         std::to_string(rm.ceiling_height.value()))});

        bool poly_ok = rm.boundary.vertices.size() >= 3U &&
                       rm.boundary.vertices.size() <= kMaxPolygonVertices;
        if (poly_ok) {
            for (const auto& v : rm.boundary.vertices) {
                if (!is_finite_point2d(v)) {
                    poly_ok = false;
                    break;
                }
            }
        }
        if (poly_ok && rm.compute_area().value() <= kMinPolygonAreaSqM) {
            poly_ok = false;
        }
        report.add(validation::ValidationResult{
            poly_ok, "RoomBoundaryValid[" + idx + "]",
            poly_ok ? "ok"
                    : (rpath + ".boundary | expected 3..128 finite vertices & positive area | actual vertices=" +
                       std::to_string(rm.boundary.vertices.size()))});

        if (floors_ != nullptr) {
            const auto fl_it = floor_map.find(rm.floor_id);
            const bool floor_exists = (fl_it != floor_map.end());
            report.add(validation::ValidationResult{
                floor_exists, "RoomFloorExists[" + idx + "]",
                floor_exists ? "ok"
                             : (rpath + ".floor_id | expected existing floor | actual unknown floor_id=" +
                                std::to_string(rm.floor_id.value()))});

            if (floor_exists && poly_ok) {
                bool contained = true;
                for (const auto& v : rm.boundary.vertices) {
                    if (!point_in_rectangle(v, fl_it->second->footprint)) {
                        contained = false;
                        break;
                    }
                }
                report.add(validation::ValidationResult{
                    contained, "RoomContainedInFloor[" + idx + "]",
                    contained ? "ok"
                              : (rpath + ".boundary | expected polygon inside floor id=" +
                                 std::to_string(rm.floor_id.value()) + " footprint")});
            }
        }
    }

    for (const auto* rule : custom_rules_) {
        if (rule != nullptr) {
            report.add(rule->evaluate(subject, context));
        }
    }

    return report;
}

std::vector<std::uint8_t> RoomCollectionSerializer::serialize_bytes(
    const serialization::Serializable& obj) const {
    const auto* col = dynamic_cast<const RoomCollection*>(&obj);
    if (col == nullptr || col->rooms.size() > kMaxRoomsPerCollection) {
        return {};
    }

    std::vector<std::uint8_t> out;
    out.reserve(64U + col->rooms.size() * 128U);

    detail::append_pod(out, kRoomCollectionMagic);
    const auto ver = col->schema_version();
    detail::append_pod(out, ver.major);
    detail::append_pod(out, ver.minor);
    detail::append_pod(out, ver.patch);

    const std::uint64_t b_id = col->building_id.value();
    detail::append_pod(out, b_id);

    const auto count = static_cast<std::uint32_t>(col->rooms.size());
    detail::append_pod(out, count);

    for (const auto& rm : col->rooms) {
        if (rm.boundary.vertices.size() > kMaxPolygonVertices) {
            return {};
        }
        const std::uint64_t r_id = rm.id.value();
        const std::uint64_t f_id = rm.floor_id.value();
        const std::uint64_t z_id = rm.zone_id.value();
        detail::append_pod(out, r_id);
        detail::append_pod(out, f_id);
        detail::append_pod(out, z_id);

        if (!detail::append_bounded_string(out, rm.label, kMaxRoomLabelBytes)) {
            return {};
        }

        const auto type_raw = static_cast<std::uint8_t>(rm.type);
        detail::append_pod(out, type_raw);

        const double ceil_h = rm.ceiling_height.value();
        detail::append_pod(out, ceil_h);

        const auto v_count = static_cast<std::uint32_t>(rm.boundary.vertices.size());
        detail::append_pod(out, v_count);
        for (const auto& v : rm.boundary.vertices) {
            detail::append_pod(out, v.x);
            detail::append_pod(out, v.y);
        }
    }

    return out;
}

bool RoomCollectionSerializer::deserialize_bytes(const std::vector<std::uint8_t>& data,
                                                 serialization::Serializable& out_obj) const {
    auto* col = dynamic_cast<RoomCollection*>(&out_obj);
    if (col == nullptr) {
        return false;
    }

    std::size_t offset = 0U;
    std::uint32_t magic = 0U;
    serialization::ContractVersion ver{};
    if (!detail::read_pod(data, offset, magic) || magic != kRoomCollectionMagic) {
        return false;
    }
    if (!detail::read_pod(data, offset, ver.major) ||
        !detail::read_pod(data, offset, ver.minor) ||
        !detail::read_pod(data, offset, ver.patch)) {
        return false;
    }
    if (!ver.is_forward_compatible_with(kRoomCollectionContractVersion)) {
        return false;
    }

    RoomCollection parsed;
    std::uint64_t b_id = 0U;
    std::uint32_t count = 0U;
    if (!detail::read_pod(data, offset, b_id) || !detail::read_pod(data, offset, count) ||
        count > kMaxRoomsPerCollection) {
        return false;
    }
    parsed.building_id = domain::ids::BuildingId(b_id);
    parsed.rooms.reserve(count);

    for (std::uint32_t i = 0U; i < count; ++i) {
        RoomModel rm;
        std::uint64_t r_id = 0U;
        std::uint64_t f_id = 0U;
        std::uint64_t z_id = 0U;
        std::uint8_t type_raw = 0U;
        double ceil_h = 0.0;
        std::uint32_t v_count = 0U;

        if (!detail::read_pod(data, offset, r_id) || !detail::read_pod(data, offset, f_id) ||
            !detail::read_pod(data, offset, z_id) ||
            !detail::read_bounded_string(data, offset, rm.label, kMaxRoomLabelBytes) ||
            !detail::read_pod(data, offset, type_raw) ||
            type_raw > static_cast<std::uint8_t>(RoomType::Other) ||
            !detail::read_pod(data, offset, ceil_h) ||
            !detail::read_pod(data, offset, v_count) || v_count > kMaxPolygonVertices) {
            return false;
        }

        rm.id = domain::ids::RoomId(r_id);
        rm.floor_id = domain::ids::FloorId(f_id);
        rm.zone_id = domain::ids::ZoneId(z_id);
        rm.type = static_cast<RoomType>(type_raw);
        rm.ceiling_height = units::Distance(ceil_h);
        rm.boundary.vertices.reserve(v_count);

        for (std::uint32_t v = 0U; v < v_count; ++v) {
            geometry::Point2D pt{};
            if (!detail::read_pod(data, offset, pt.x) || !detail::read_pod(data, offset, pt.y)) {
                return false;
            }
            rm.boundary.vertices.push_back(pt);
        }

        parsed.rooms.push_back(std::move(rm));
    }

    if (ver.minor == kRoomCollectionContractVersion.minor && offset != data.size()) {
        return false;
    }

    *col = std::move(parsed);
    return true;
}

} // namespace firevision::building_state
