#include "firevision/building_state/zone_model.hpp"

#include <cmath>
#include <map>
#include <set>

#include "binary_codec_helpers.hpp"

namespace firevision::building_state {

namespace {

inline constexpr double kMinZoneAreaSqM = 1e-6;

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

double polygon_area_abs(const geometry::Polygon& poly) noexcept {
    if (poly.vertices.size() < 3U) {
        return 0.0;
    }
    double signed_twice = 0.0;
    const std::size_t n = poly.vertices.size();
    for (std::size_t i = 0U; i < n; ++i) {
        const auto& p1 = poly.vertices[i];
        const auto& p2 = poly.vertices[(i + 1U) % n];
        if (!is_finite_point2d(p1) || !is_finite_point2d(p2)) {
            return 0.0;
        }
        signed_twice += (p1.x * p2.y) - (p2.x * p1.y);
    }
    return std::abs(signed_twice) * 0.5;
}

template <typename IdType>
bool serialize_id_list(std::vector<std::uint8_t>& out, const std::vector<IdType>& ids) {
    if (ids.size() > kMaxZoneMembers) {
        return false;
    }
    const auto cnt = static_cast<std::uint32_t>(ids.size());
    detail::append_pod(out, cnt);
    for (const auto& id : ids) {
        const std::uint64_t raw = id.value();
        detail::append_pod(out, raw);
    }
    return true;
}

template <typename IdType>
bool deserialize_id_list(const std::vector<std::uint8_t>& data,
                         std::size_t& offset,
                         std::vector<IdType>& out) {
    std::uint32_t cnt = 0U;
    if (!detail::read_pod(data, offset, cnt) || cnt > kMaxZoneMembers) {
        return false;
    }
    out.clear();
    out.reserve(cnt);
    for (std::uint32_t i = 0U; i < cnt; ++i) {
        std::uint64_t raw = 0U;
        if (!detail::read_pod(data, offset, raw)) {
            return false;
        }
        out.emplace_back(raw);
    }
    return true;
}

} // namespace

ZoneCollection::ZoneCollection(const ZoneCollection& other) : building_id(other.building_id) {
    const std::size_t n = other.zones.size();
    constexpr std::size_t kMaxSafe =
        static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()) / sizeof(ZoneModel);
    if (n == 0U || n > kMaxSafe) {
        return;
    }
    zones.reserve(n);
    for (std::size_t i = 0U; i < n; ++i) {
        const ZoneModel& src = other.zones[i];
        zones.emplace_back();
        ZoneModel& dst = zones.back();
        dst.id = src.id;
        dst.building_id = src.building_id;
        dst.floor_id = src.floor_id;
        dst.name = src.name;
        dst.classification = src.classification;
        detail::copy_vector_bounded(dst.boundary.vertices, src.boundary.vertices);
        detail::copy_vector_bounded(dst.member_rooms, src.member_rooms);
        detail::copy_vector_bounded(dst.member_corridors, src.member_corridors);
    }
}

ZoneCollection& ZoneCollection::operator=(const ZoneCollection& other) {
    if (this == &other) {
        return *this;
    }
    ZoneCollection copy(other);
    *this = std::move(copy);
    return *this;
}

ZoneCollectionValidator::ZoneCollectionValidator(const FloorCollection* floors,
                                                 const RoomCollection* rooms,
                                                 const InfrastructureCollection* infra) noexcept
    : floors_(floors), rooms_(rooms), infra_(infra) {}

void ZoneCollectionValidator::add_rule(const validation::ValidationRule<ZoneCollection>& rule) {
    custom_rules_.push_back(&rule);
}

validation::ValidationReport ZoneCollectionValidator::validate(
    const ZoneCollection& subject,
    const validation::ValidationContext& context) const {
    validation::ValidationReport report;

    report.add(validation::ValidationResult{
        subject.building_id.is_valid(), "BuildingIdValid",
        subject.building_id.is_valid() ? "ok" : "ZoneCollection building_id must be valid"});

    const bool count_ok = subject.zones.size() <= kMaxZonesPerCollection;
    report.add(validation::ValidationResult{
        count_ok, "ZoneCountBounded",
        count_ok ? "ok" : "ZoneCollection exceeds kMaxZonesPerCollection"});

    std::map<domain::ids::FloorId, const FloorModel*> floor_map;
    if (floors_ != nullptr) {
        const bool bld_ok = floors_->building_id == subject.building_id;
        report.add(validation::ValidationResult{
            bld_ok, "FloorsBuildingMatch",
            bld_ok ? "ok" : "FloorCollection building_id does not match ZoneCollection"});
        for (const auto& fl : floors_->floors) {
            floor_map[fl.id] = &fl;
        }
    }

    std::map<domain::ids::RoomId, domain::ids::FloorId> room_floors;
    if (rooms_ != nullptr) {
        for (const auto& rm : rooms_->rooms) {
            room_floors[rm.id] = rm.floor_id;
        }
    }

    std::map<CorridorId, domain::ids::FloorId> corridor_floors;
    if (infra_ != nullptr) {
        for (const auto& c : infra_->corridors) {
            corridor_floors[c.id] = c.floor_id;
        }
    }

    std::set<domain::ids::ZoneId> seen_ids;
    for (std::size_t i = 0U; i < subject.zones.size(); ++i) {
        const ZoneModel& zn = subject.zones[i];
        const std::string idx = std::to_string(i);
        const std::string zpath = "path=zones[" + idx + "] (id=" + std::to_string(zn.id.value()) + ")";

        const bool id_ok = zn.id.is_valid() && seen_ids.insert(zn.id).second;
        report.add(validation::ValidationResult{
            id_ok, "ZoneIdUnique[" + idx + "]",
            id_ok ? "ok" : (zpath + ".id | expected valid unique ZoneId | actual=" + std::to_string(zn.id.value()))});

        const bool bld_match = zn.building_id == subject.building_id;
        report.add(validation::ValidationResult{
            bld_match, "ZoneBuildingMatch[" + idx + "]",
            bld_match ? "ok"
                      : (zpath + ".building_id | expected=" + std::to_string(subject.building_id.value()) +
                         " | actual=" + std::to_string(zn.building_id.value()))});

        const bool fl_valid = zn.floor_id.is_valid() &&
                              (floors_ == nullptr || floor_map.count(zn.floor_id) == 1U);
        report.add(validation::ValidationResult{
            fl_valid, "ZoneFloorValid[" + idx + "]",
            fl_valid ? "ok"
                     : (zpath + ".floor_id | expected known valid floor | actual=" +
                        std::to_string(zn.floor_id.value()))});

        const bool name_ok = !zn.name.empty() && zn.name.size() <= kMaxZoneNameBytes;
        report.add(validation::ValidationResult{
            name_ok, "ZoneNameValid[" + idx + "]",
            name_ok ? "ok"
                    : (zpath + ".name | expected length in [1, 64] | actual length=" +
                       std::to_string(zn.name.size()))});

        const bool class_ok = zn.classification != ZoneClassification::Unspecified;
        report.add(validation::ValidationResult{
            class_ok, "ZoneClassificationSpecified[" + idx + "]",
            class_ok ? "ok" : (zpath + ".classification | expected != Unspecified | actual=Unspecified")});

        const bool has_geom = !zn.boundary.vertices.empty();
        const bool has_members = !zn.member_rooms.empty() || !zn.member_corridors.empty();
        report.add(validation::ValidationResult{
            has_geom || has_members, "ZoneHasGeometryOrMembers[" + idx + "]",
            (has_geom || has_members) ? "ok"
                                      : (zpath + " | expected non-empty boundary or member_rooms/member_corridors")});

        if (has_geom) {
            bool poly_ok = zn.boundary.vertices.size() >= 3U &&
                           zn.boundary.vertices.size() <= kMaxPolygonVertices;
            if (poly_ok) {
                for (const auto& pt : zn.boundary.vertices) {
                    if (!is_finite_point2d(pt)) {
                        poly_ok = false;
                        break;
                    }
                }
            }
            if (poly_ok && polygon_area_abs(zn.boundary) <= kMinZoneAreaSqM) {
                poly_ok = false;
            }
            if (poly_ok && floors_ != nullptr && fl_valid) {
                const auto* fl = floor_map[zn.floor_id];
                for (const auto& pt : zn.boundary.vertices) {
                    if (!point_in_rectangle(pt, fl->footprint)) {
                        poly_ok = false;
                        break;
                    }
                }
            }
            report.add(validation::ValidationResult{
                poly_ok, "ZoneBoundaryValid[" + idx + "]",
                poly_ok ? "ok"
                        : (zpath + ".boundary | expected valid polygon inside floor id=" +
                           std::to_string(zn.floor_id.value()) + " footprint")});
        }

        bool members_ok =
            zn.member_rooms.size() <= kMaxZoneMembers && zn.member_corridors.size() <= kMaxZoneMembers;
        if (members_ok) {
            std::set<domain::ids::RoomId> seen_rooms;
            for (const auto& rid : zn.member_rooms) {
                if (!rid.is_valid() || !seen_rooms.insert(rid).second) {
                    members_ok = false;
                    break;
                }
                if (rooms_ != nullptr) {
                    const auto it = room_floors.find(rid);
                    if (it == room_floors.end() || it->second != zn.floor_id) {
                        members_ok = false;
                        break;
                    }
                }
            }
        }
        if (members_ok) {
            std::set<CorridorId> seen_corridors;
            for (const auto& cid : zn.member_corridors) {
                if (!cid.is_valid() || !seen_corridors.insert(cid).second) {
                    members_ok = false;
                    break;
                }
                if (infra_ != nullptr) {
                    const auto it = corridor_floors.find(cid);
                    if (it == corridor_floors.end() || it->second != zn.floor_id) {
                        members_ok = false;
                        break;
                    }
                }
            }
        }
        report.add(validation::ValidationResult{
            members_ok, "ZoneMembersValid[" + idx + "]",
            members_ok ? "ok"
                       : (zpath + ".member_rooms/member_corridors | expected valid unique IDs on floor_id=" +
                          std::to_string(zn.floor_id.value()))});
    }

    for (const auto* rule : custom_rules_) {
        if (rule != nullptr) {
            report.add(rule->evaluate(subject, context));
        }
    }

    return report;
}

std::vector<std::uint8_t> ZoneCollectionSerializer::serialize_bytes(
    const serialization::Serializable& obj) const {
    const auto* col = dynamic_cast<const ZoneCollection*>(&obj);
    if (col == nullptr || col->zones.size() > kMaxZonesPerCollection) {
        return {};
    }

    std::vector<std::uint8_t> out;
    out.reserve(128U + col->zones.size() * 128U);

    detail::append_pod(out, kZoneCollectionMagic);
    const auto ver = col->schema_version();
    detail::append_pod(out, ver.major);
    detail::append_pod(out, ver.minor);
    detail::append_pod(out, ver.patch);

    detail::append_pod(out, col->building_id.value());
    const auto cnt = static_cast<std::uint32_t>(col->zones.size());
    detail::append_pod(out, cnt);

    for (const auto& zn : col->zones) {
        if (zn.boundary.vertices.size() > kMaxPolygonVertices) {
            return {};
        }
        detail::append_pod(out, zn.id.value());
        detail::append_pod(out, zn.building_id.value());
        detail::append_pod(out, zn.floor_id.value());
        if (!detail::append_bounded_string(out, zn.name, kMaxZoneNameBytes)) {
            return {};
        }
        const auto cls = static_cast<std::uint8_t>(zn.classification);
        detail::append_pod(out, cls);

        const auto v_cnt = static_cast<std::uint32_t>(zn.boundary.vertices.size());
        detail::append_pod(out, v_cnt);
        for (const auto& pt : zn.boundary.vertices) {
            detail::append_pod(out, pt.x);
            detail::append_pod(out, pt.y);
        }

        if (!serialize_id_list(out, zn.member_rooms) ||
            !serialize_id_list(out, zn.member_corridors)) {
            return {};
        }
    }

    return out;
}

bool ZoneCollectionSerializer::deserialize_bytes(const std::vector<std::uint8_t>& data,
                                                 serialization::Serializable& out_obj) const {
    auto* col = dynamic_cast<ZoneCollection*>(&out_obj);
    if (col == nullptr) {
        return false;
    }

    std::size_t offset = 0U;
    std::uint32_t magic = 0U;
    serialization::ContractVersion ver{};
    if (!detail::read_pod(data, offset, magic) || magic != kZoneCollectionMagic) {
        return false;
    }
    if (!detail::read_pod(data, offset, ver.major) ||
        !detail::read_pod(data, offset, ver.minor) ||
        !detail::read_pod(data, offset, ver.patch) ||
        !ver.is_forward_compatible_with(kZoneCollectionContractVersion)) {
        return false;
    }

    ZoneCollection parsed;
    std::uint64_t b_id = 0U;
    std::uint32_t cnt = 0U;
    if (!detail::read_pod(data, offset, b_id) || !detail::read_pod(data, offset, cnt) ||
        cnt > kMaxZonesPerCollection) {
        return false;
    }
    parsed.building_id = domain::ids::BuildingId(b_id);
    parsed.zones.reserve(cnt);

    for (std::uint32_t i = 0U; i < cnt; ++i) {
        ZoneModel zn;
        std::uint64_t zid = 0U;
        std::uint64_t bid = 0U;
        std::uint64_t fid = 0U;
        std::uint8_t cls = 0U;
        std::uint32_t v_cnt = 0U;

        if (!detail::read_pod(data, offset, zid) || !detail::read_pod(data, offset, bid) ||
            !detail::read_pod(data, offset, fid) ||
            !detail::read_bounded_string(data, offset, zn.name, kMaxZoneNameBytes) ||
            !detail::read_pod(data, offset, cls) ||
            cls > static_cast<std::uint8_t>(ZoneClassification::OperationalSector) ||
            !detail::read_pod(data, offset, v_cnt) || v_cnt > kMaxPolygonVertices) {
            return false;
        }
        zn.id = domain::ids::ZoneId(zid);
        zn.building_id = domain::ids::BuildingId(bid);
        zn.floor_id = domain::ids::FloorId(fid);
        zn.classification = static_cast<ZoneClassification>(cls);
        zn.boundary.vertices.reserve(v_cnt);

        for (std::uint32_t v = 0U; v < v_cnt; ++v) {
            geometry::Point2D pt{};
            if (!detail::read_pod(data, offset, pt.x) || !detail::read_pod(data, offset, pt.y)) {
                return false;
            }
            zn.boundary.vertices.push_back(pt);
        }

        if (!deserialize_id_list(data, offset, zn.member_rooms) ||
            !deserialize_id_list(data, offset, zn.member_corridors)) {
            return false;
        }

        parsed.zones.push_back(std::move(zn));
    }

    if (ver.minor == kZoneCollectionContractVersion.minor && offset != data.size()) {
        return false;
    }

    *col = std::move(parsed);
    return true;
}

} // namespace firevision::building_state
