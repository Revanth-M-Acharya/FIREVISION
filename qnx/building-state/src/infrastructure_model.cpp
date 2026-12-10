#include "firevision/building_state/infrastructure_model.hpp"

#include <cmath>
#include <set>

#include "binary_codec_helpers.hpp"

namespace firevision::building_state {

namespace {

inline constexpr double kMinSegmentLenSq = 1e-6;

bool is_finite_point2d(const geometry::Point2D& pt) noexcept {
    return std::isfinite(pt.x) && std::isfinite(pt.y);
}

bool is_finite_point3d(const geometry::Point3D& pt) noexcept {
    return std::isfinite(pt.x) && std::isfinite(pt.y) && std::isfinite(pt.z);
}

bool is_positive_distance(units::Distance d) noexcept {
    return std::isfinite(d.value()) && d.value() > 0.0;
}

bool is_non_negative_distance(units::Distance d) noexcept {
    return std::isfinite(d.value()) && d.value() >= 0.0;
}

template <typename IdType>
bool validate_floor_list(const std::vector<IdType>& floor_ids,
                         const std::set<domain::ids::FloorId>* known_floors) {
    if (floor_ids.size() < 2U || floor_ids.size() > kMaxConnectedRefs) {
        return false;
    }
    std::set<IdType> seen;
    for (const auto& fid : floor_ids) {
        if (!fid.is_valid() || !seen.insert(fid).second) {
            return false;
        }
        if (known_floors != nullptr && known_floors->count(fid) == 0U) {
            return false;
        }
    }
    return true;
}

bool space_ref_valid(const SpaceRef& ref,
                     const std::set<std::uint64_t>& corridor_ids,
                     const std::set<std::uint64_t>& stair_ids,
                     const std::set<std::uint64_t>& elevator_ids,
                     const std::set<std::uint64_t>& exit_ids,
                     const std::set<std::uint64_t>* known_room_ids) {
    switch (ref.kind) {
        case SpaceKind::Unspecified:
            return false;
        case SpaceKind::Exterior:
            return ref.id == 0U;
        case SpaceKind::Room:
            return ref.id != 0U && (known_room_ids == nullptr || known_room_ids->count(ref.id) == 1U);
        case SpaceKind::Corridor:
            return ref.id != 0U && corridor_ids.count(ref.id) == 1U;
        case SpaceKind::Staircase:
            return ref.id != 0U && stair_ids.count(ref.id) == 1U;
        case SpaceKind::Elevator:
            return ref.id != 0U && elevator_ids.count(ref.id) == 1U;
        case SpaceKind::Exit:
            return ref.id != 0U && exit_ids.count(ref.id) == 1U;
    }
    return false;
}

bool serialize_space_ref(std::vector<std::uint8_t>& out, const SpaceRef& ref) {
    const auto k = static_cast<std::uint8_t>(ref.kind);
    detail::append_pod(out, k);
    detail::append_pod(out, ref.id);
    return true;
}

bool deserialize_space_ref(const std::vector<std::uint8_t>& data,
                           std::size_t& offset,
                           SpaceRef& out) {
    std::uint8_t k = 0U;
    if (!detail::read_pod(data, offset, k) ||
        k > static_cast<std::uint8_t>(SpaceKind::Exterior) ||
        !detail::read_pod(data, offset, out.id)) {
        return false;
    }
    out.kind = static_cast<SpaceKind>(k);
    return true;
}

template <typename IdType>
bool serialize_id_vec(std::vector<std::uint8_t>& out, const std::vector<IdType>& ids) {
    if (ids.size() > kMaxConnectedRefs) {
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
bool deserialize_id_vec(const std::vector<std::uint8_t>& data,
                        std::size_t& offset,
                        std::vector<IdType>& out) {
    std::uint32_t cnt = 0U;
    if (!detail::read_pod(data, offset, cnt) || cnt > kMaxConnectedRefs) {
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

InfrastructureCollection::InfrastructureCollection(const InfrastructureCollection& other)
    : building_id(other.building_id) {
    const std::size_t corr_n = other.corridors.size();
    constexpr std::size_t kMaxCorr =
        static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()) / sizeof(CorridorModel);
    if (corr_n > 0U && corr_n <= kMaxCorr) {
        corridors.reserve(corr_n);
        for (std::size_t i = 0U; i < corr_n; ++i) {
            const CorridorModel& s = other.corridors[i];
            corridors.emplace_back();
            CorridorModel& d = corridors.back();
            d.id = s.id;
            d.floor_id = s.floor_id;
            d.label = s.label;
            d.centerline = s.centerline;
            d.width = s.width;
            detail::copy_vector_bounded(d.connected_rooms, s.connected_rooms);
        }
    }

    detail::copy_vector_bounded(doors, other.doors);
    detail::copy_vector_bounded(windows, other.windows);

    const std::size_t stair_n = other.staircases.size();
    constexpr std::size_t kMaxStair =
        static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()) /
        sizeof(StaircaseModel);
    if (stair_n > 0U && stair_n <= kMaxStair) {
        staircases.reserve(stair_n);
        for (std::size_t i = 0U; i < stair_n; ++i) {
            const StaircaseModel& s = other.staircases[i];
            staircases.emplace_back();
            StaircaseModel& d = staircases.back();
            d.id = s.id;
            d.building_id = s.building_id;
            d.label = s.label;
            d.position = s.position;
            d.width = s.width;
            detail::copy_vector_bounded(d.connected_floors, s.connected_floors);
            d.enclosed = s.enclosed;
        }
    }

    const std::size_t elev_n = other.elevators.size();
    constexpr std::size_t kMaxElev =
        static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()) /
        sizeof(ElevatorModel);
    if (elev_n > 0U && elev_n <= kMaxElev) {
        elevators.reserve(elev_n);
        for (std::size_t i = 0U; i < elev_n; ++i) {
            const ElevatorModel& s = other.elevators[i];
            elevators.emplace_back();
            ElevatorModel& d = elevators.back();
            d.id = s.id;
            d.building_id = s.building_id;
            d.label = s.label;
            d.position = s.position;
            d.cab_size = s.cab_size;
            detail::copy_vector_bounded(d.served_floors, s.served_floors);
            d.firefighter_service_capable = s.firefighter_service_capable;
        }
    }

    detail::copy_vector_bounded(exits, other.exits);
}

InfrastructureCollection& InfrastructureCollection::operator=(
    const InfrastructureCollection& other) {
    if (this == &other) {
        return *this;
    }
    InfrastructureCollection copy(other);
    *this = std::move(copy);
    return *this;
}

InfrastructureValidator::InfrastructureValidator(const FloorCollection* floors,
                                                 const RoomCollection* rooms) noexcept
    : floors_(floors), rooms_(rooms) {}

void InfrastructureValidator::add_rule(
    const validation::ValidationRule<InfrastructureCollection>& rule) {
    custom_rules_.push_back(&rule);
}

validation::ValidationReport InfrastructureValidator::validate(
    const InfrastructureCollection& subject,
    const validation::ValidationContext& context) const {
    validation::ValidationReport report;

    report.add(validation::ValidationResult{
        subject.building_id.is_valid(), "BuildingIdValid",
        subject.building_id.is_valid() ? "ok" : "InfrastructureCollection building_id must be valid"});

    const bool bounded =
        subject.corridors.size() <= kMaxInfraItemsPerFamily &&
        subject.doors.size() <= kMaxInfraItemsPerFamily &&
        subject.windows.size() <= kMaxInfraItemsPerFamily &&
        subject.staircases.size() <= kMaxInfraItemsPerFamily &&
        subject.elevators.size() <= kMaxInfraItemsPerFamily &&
        subject.exits.size() <= kMaxInfraItemsPerFamily;
    report.add(validation::ValidationResult{
        bounded, "InfraCountsBounded",
        bounded ? "ok" : "Infrastructure collection family exceeds kMaxInfraItemsPerFamily"});

    std::set<domain::ids::FloorId> known_floors_storage;
    const std::set<domain::ids::FloorId>* known_floors = nullptr;
    if (floors_ != nullptr) {
        for (const auto& f : floors_->floors) {
            known_floors_storage.insert(f.id);
        }
        known_floors = &known_floors_storage;
    }

    std::set<std::uint64_t> known_rooms_storage;
    const std::set<std::uint64_t>* known_rooms = nullptr;
    if (rooms_ != nullptr) {
        for (const auto& r : rooms_->rooms) {
            known_rooms_storage.insert(r.id.value());
        }
        known_rooms = &known_rooms_storage;
    }

    std::set<std::uint64_t> corridor_ids;
    std::set<std::uint64_t> stair_ids;
    std::set<std::uint64_t> elevator_ids;
    std::set<std::uint64_t> exit_ids;

    for (std::size_t i = 0U; i < subject.corridors.size(); ++i) {
        const auto& c = subject.corridors[i];
        const std::string idx = std::to_string(i);
        const bool id_ok = c.id.is_valid() && corridor_ids.insert(c.id.value()).second;
        const bool fl_ok = c.floor_id.is_valid() &&
                           (known_floors == nullptr || known_floors->count(c.floor_id) == 1U);
        const bool lbl_ok = !c.label.empty() && c.label.size() <= kMaxInfraLabelBytes;
        const double dx = c.centerline.end.x - c.centerline.start.x;
        const double dy = c.centerline.end.y - c.centerline.start.y;
        const double dz = c.centerline.end.z - c.centerline.start.z;
        const bool seg_ok = is_finite_point3d(c.centerline.start) &&
                            is_finite_point3d(c.centerline.end) &&
                            ((dx * dx + dy * dy + dz * dz) > kMinSegmentLenSq) &&
                            is_positive_distance(c.width);
        bool rooms_ok = c.connected_rooms.size() <= kMaxConnectedRefs;
        if (rooms_ok && known_rooms != nullptr) {
            for (const auto& rid : c.connected_rooms) {
                if (!rid.is_valid() || known_rooms->count(rid.value()) == 0U) {
                    rooms_ok = false;
                    break;
                }
            }
        }
        const bool all_ok = id_ok && fl_ok && lbl_ok && seg_ok && rooms_ok;
        report.add(validation::ValidationResult{
            all_ok, "CorridorValid[" + idx + "]",
            all_ok ? "ok"
                   : ("path=infrastructure.corridors[" + idx + "] (id=" + std::to_string(c.id.value()) +
                      ") | id_ok=" + std::to_string(id_ok) + " floor_ok=" + std::to_string(fl_ok) +
                      " label_ok=" + std::to_string(lbl_ok) + " seg_ok=" + std::to_string(seg_ok) +
                      " connected_rooms_ok=" + std::to_string(rooms_ok))});
    }

    for (std::size_t i = 0U; i < subject.staircases.size(); ++i) {
        const auto& s = subject.staircases[i];
        const std::string idx = std::to_string(i);
        const bool ok = s.id.is_valid() && stair_ids.insert(s.id.value()).second &&
                        s.building_id == subject.building_id &&
                        !s.label.empty() && s.label.size() <= kMaxInfraLabelBytes &&
                        is_finite_point2d(s.position) && is_positive_distance(s.width) &&
                        validate_floor_list(s.connected_floors, known_floors);
        report.add(validation::ValidationResult{
            ok, "StaircaseValid[" + idx + "]",
            ok ? "ok"
               : ("path=infrastructure.staircases[" + idx + "] (id=" + std::to_string(s.id.value()) +
                  ") | expected valid unique id, matching building_id, label, position, width>0, valid connected_floors")});
    }

    for (std::size_t i = 0U; i < subject.elevators.size(); ++i) {
        const auto& e = subject.elevators[i];
        const std::string idx = std::to_string(i);
        const bool ok = e.id.is_valid() && elevator_ids.insert(e.id.value()).second &&
                        e.building_id == subject.building_id &&
                        !e.label.empty() && e.label.size() <= kMaxInfraLabelBytes &&
                        is_finite_point2d(e.position) &&
                        is_positive_distance(e.cab_size.width) &&
                        is_positive_distance(e.cab_size.height) &&
                        validate_floor_list(e.served_floors, known_floors);
        report.add(validation::ValidationResult{
            ok, "ElevatorValid[" + idx + "]",
            ok ? "ok"
               : ("path=infrastructure.elevators[" + idx + "] (id=" + std::to_string(e.id.value()) +
                  ") | expected valid unique id, matching building_id, label, cab_size>0, valid served_floors")});
    }

    for (std::size_t i = 0U; i < subject.exits.size(); ++i) {
        const auto& ex = subject.exits[i];
        const std::string idx = std::to_string(i);
        const bool id_ok = ex.id.is_valid() && exit_ids.insert(ex.id.value()).second;
        const bool fl_ok = ex.floor_id.is_valid() &&
                           (known_floors == nullptr || known_floors->count(ex.floor_id) == 1U);
        const bool geom_ok = !ex.label.empty() && ex.label.size() <= kMaxInfraLabelBytes &&
                             is_finite_point2d(ex.position) && is_positive_distance(ex.width);
        const bool sp_ok = space_ref_valid(ex.connected_space, corridor_ids, stair_ids,
                                           elevator_ids, exit_ids, known_rooms);
        const bool all_ok = id_ok && fl_ok && geom_ok && sp_ok;
        report.add(validation::ValidationResult{
            all_ok, "ExitValid[" + idx + "]",
            all_ok ? "ok"
                   : ("path=infrastructure.exits[" + idx + "] (id=" + std::to_string(ex.id.value()) +
                      ") | id_ok=" + std::to_string(id_ok) + " floor_ok=" + std::to_string(fl_ok) +
                      " geom_ok=" + std::to_string(geom_ok) + " connected_space_ok=" + std::to_string(sp_ok))});
    }

    std::set<std::uint64_t> door_ids;
    for (std::size_t i = 0U; i < subject.doors.size(); ++i) {
        const auto& d = subject.doors[i];
        const std::string idx = std::to_string(i);
        const bool id_ok = d.id.is_valid() && door_ids.insert(d.id.value()).second;
        const bool fl_ok = d.floor_id.is_valid() &&
                           (known_floors == nullptr || known_floors->count(d.floor_id) == 1U);
        const bool geom_ok = !d.label.empty() && d.label.size() <= kMaxInfraLabelBytes &&
                             is_finite_point2d(d.position) && is_positive_distance(d.width);
        const bool endpoints_ok =
            d.space_a != d.space_b &&
            space_ref_valid(d.space_a, corridor_ids, stair_ids, elevator_ids, exit_ids, known_rooms) &&
            space_ref_valid(d.space_b, corridor_ids, stair_ids, elevator_ids, exit_ids, known_rooms);
        const bool all_ok = id_ok && fl_ok && geom_ok && endpoints_ok;
        report.add(validation::ValidationResult{
            all_ok, "DoorValid[" + idx + "]",
            all_ok ? "ok"
                   : ("path=infrastructure.doors[" + idx + "] (id=" + std::to_string(d.id.value()) +
                      ") | id_ok=" + std::to_string(id_ok) + " floor_ok=" + std::to_string(fl_ok) +
                      " geom_ok=" + std::to_string(geom_ok) + " endpoints_ok=" + std::to_string(endpoints_ok))});
    }

    std::set<std::uint64_t> window_ids;
    for (std::size_t i = 0U; i < subject.windows.size(); ++i) {
        const auto& w = subject.windows[i];
        const std::string idx = std::to_string(i);
        const bool ok = w.id.is_valid() && window_ids.insert(w.id.value()).second &&
                        w.floor_id.is_valid() &&
                        (known_floors == nullptr || known_floors->count(w.floor_id) == 1U) &&
                        w.room_id.is_valid() &&
                        (known_rooms == nullptr || known_rooms->count(w.room_id.value()) == 1U) &&
                        is_finite_point2d(w.position) && is_positive_distance(w.width) &&
                        is_non_negative_distance(w.sill_height);
        report.add(validation::ValidationResult{
            ok, "WindowValid[" + idx + "]",
            ok ? "ok"
               : ("path=infrastructure.windows[" + idx + "] (id=" + std::to_string(w.id.value()) +
                  ", floor_id=" + std::to_string(w.floor_id.value()) + ", room_id=" +
                  std::to_string(w.room_id.value()) + ") | expected valid unique id, known floor/room, finite geometry")});
    }

    for (const auto* rule : custom_rules_) {
        if (rule != nullptr) {
            report.add(rule->evaluate(subject, context));
        }
    }

    return report;
}

std::vector<std::uint8_t> InfrastructureSerializer::serialize_bytes(
    const serialization::Serializable& obj) const {
    const auto* col = dynamic_cast<const InfrastructureCollection*>(&obj);
    if (col == nullptr || col->corridors.size() > kMaxInfraItemsPerFamily ||
        col->doors.size() > kMaxInfraItemsPerFamily ||
        col->windows.size() > kMaxInfraItemsPerFamily ||
        col->staircases.size() > kMaxInfraItemsPerFamily ||
        col->elevators.size() > kMaxInfraItemsPerFamily ||
        col->exits.size() > kMaxInfraItemsPerFamily) {
        return {};
    }

    std::vector<std::uint8_t> out;
    out.reserve(512U);

    detail::append_pod(out, kInfrastructureMagic);
    const auto ver = col->schema_version();
    detail::append_pod(out, ver.major);
    detail::append_pod(out, ver.minor);
    detail::append_pod(out, ver.patch);
    detail::append_pod(out, col->building_id.value());

    const auto c_cnt = static_cast<std::uint32_t>(col->corridors.size());
    detail::append_pod(out, c_cnt);
    for (const auto& c : col->corridors) {
        detail::append_pod(out, c.id.value());
        detail::append_pod(out, c.floor_id.value());
        if (!detail::append_bounded_string(out, c.label, kMaxInfraLabelBytes)) {
            return {};
        }
        detail::append_pod(out, c.centerline.start.x);
        detail::append_pod(out, c.centerline.start.y);
        detail::append_pod(out, c.centerline.start.z);
        detail::append_pod(out, c.centerline.end.x);
        detail::append_pod(out, c.centerline.end.y);
        detail::append_pod(out, c.centerline.end.z);
        detail::append_pod(out, c.width.value());
        if (!serialize_id_vec(out, c.connected_rooms)) {
            return {};
        }
    }

    const auto d_cnt = static_cast<std::uint32_t>(col->doors.size());
    detail::append_pod(out, d_cnt);
    for (const auto& d : col->doors) {
        detail::append_pod(out, d.id.value());
        detail::append_pod(out, d.floor_id.value());
        if (!detail::append_bounded_string(out, d.label, kMaxInfraLabelBytes)) {
            return {};
        }
        detail::append_pod(out, d.position.x);
        detail::append_pod(out, d.position.y);
        detail::append_pod(out, d.width.value());
        serialize_space_ref(out, d.space_a);
        serialize_space_ref(out, d.space_b);
        const std::uint8_t fr = d.fire_rated ? 1U : 0U;
        detail::append_pod(out, fr);
    }

    const auto w_cnt = static_cast<std::uint32_t>(col->windows.size());
    detail::append_pod(out, w_cnt);
    for (const auto& w : col->windows) {
        detail::append_pod(out, w.id.value());
        detail::append_pod(out, w.floor_id.value());
        detail::append_pod(out, w.room_id.value());
        detail::append_pod(out, w.position.x);
        detail::append_pod(out, w.position.y);
        detail::append_pod(out, w.width.value());
        detail::append_pod(out, w.sill_height.value());
        const std::uint8_t ec = w.egress_capable ? 1U : 0U;
        detail::append_pod(out, ec);
    }

    const auto s_cnt = static_cast<std::uint32_t>(col->staircases.size());
    detail::append_pod(out, s_cnt);
    for (const auto& s : col->staircases) {
        detail::append_pod(out, s.id.value());
        detail::append_pod(out, s.building_id.value());
        if (!detail::append_bounded_string(out, s.label, kMaxInfraLabelBytes)) {
            return {};
        }
        detail::append_pod(out, s.position.x);
        detail::append_pod(out, s.position.y);
        detail::append_pod(out, s.width.value());
        if (!serialize_id_vec(out, s.connected_floors)) {
            return {};
        }
        const std::uint8_t enc = s.enclosed ? 1U : 0U;
        detail::append_pod(out, enc);
    }

    const auto e_cnt = static_cast<std::uint32_t>(col->elevators.size());
    detail::append_pod(out, e_cnt);
    for (const auto& e : col->elevators) {
        detail::append_pod(out, e.id.value());
        detail::append_pod(out, e.building_id.value());
        if (!detail::append_bounded_string(out, e.label, kMaxInfraLabelBytes)) {
            return {};
        }
        detail::append_pod(out, e.position.x);
        detail::append_pod(out, e.position.y);
        detail::append_pod(out, e.cab_size.width.value());
        detail::append_pod(out, e.cab_size.height.value());
        if (!serialize_id_vec(out, e.served_floors)) {
            return {};
        }
        const std::uint8_t ff = e.firefighter_service_capable ? 1U : 0U;
        detail::append_pod(out, ff);
    }

    const auto ex_cnt = static_cast<std::uint32_t>(col->exits.size());
    detail::append_pod(out, ex_cnt);
    for (const auto& ex : col->exits) {
        detail::append_pod(out, ex.id.value());
        detail::append_pod(out, ex.floor_id.value());
        if (!detail::append_bounded_string(out, ex.label, kMaxInfraLabelBytes)) {
            return {};
        }
        detail::append_pod(out, ex.position.x);
        detail::append_pod(out, ex.position.y);
        detail::append_pod(out, ex.width.value());
        serialize_space_ref(out, ex.connected_space);
        const std::uint8_t le = ex.leads_exterior ? 1U : 0U;
        detail::append_pod(out, le);
    }

    return out;
}

bool InfrastructureSerializer::deserialize_bytes(const std::vector<std::uint8_t>& data,
                                                 serialization::Serializable& out_obj) const {
    auto* col = dynamic_cast<InfrastructureCollection*>(&out_obj);
    if (col == nullptr) {
        return false;
    }

    std::size_t offset = 0U;
    std::uint32_t magic = 0U;
    serialization::ContractVersion ver{};
    if (!detail::read_pod(data, offset, magic) || magic != kInfrastructureMagic) {
        return false;
    }
    if (!detail::read_pod(data, offset, ver.major) ||
        !detail::read_pod(data, offset, ver.minor) ||
        !detail::read_pod(data, offset, ver.patch) ||
        !ver.is_forward_compatible_with(kInfrastructureContractVersion)) {
        return false;
    }

    InfrastructureCollection parsed;
    std::uint64_t b_id = 0U;
    if (!detail::read_pod(data, offset, b_id)) {
        return false;
    }
    parsed.building_id = domain::ids::BuildingId(b_id);

    std::uint32_t c_cnt = 0U;
    if (!detail::read_pod(data, offset, c_cnt) || c_cnt > kMaxInfraItemsPerFamily) {
        return false;
    }
    parsed.corridors.reserve(c_cnt);
    for (std::uint32_t i = 0U; i < c_cnt; ++i) {
        CorridorModel c;
        std::uint64_t cid = 0U;
        std::uint64_t fid = 0U;
        double w = 0.0;
        if (!detail::read_pod(data, offset, cid) || !detail::read_pod(data, offset, fid) ||
            !detail::read_bounded_string(data, offset, c.label, kMaxInfraLabelBytes) ||
            !detail::read_pod(data, offset, c.centerline.start.x) ||
            !detail::read_pod(data, offset, c.centerline.start.y) ||
            !detail::read_pod(data, offset, c.centerline.start.z) ||
            !detail::read_pod(data, offset, c.centerline.end.x) ||
            !detail::read_pod(data, offset, c.centerline.end.y) ||
            !detail::read_pod(data, offset, c.centerline.end.z) ||
            !detail::read_pod(data, offset, w) ||
            !deserialize_id_vec(data, offset, c.connected_rooms)) {
            return false;
        }
        c.id = CorridorId(cid);
        c.floor_id = domain::ids::FloorId(fid);
        c.width = units::Distance(w);
        parsed.corridors.push_back(std::move(c));
    }

    std::uint32_t d_cnt = 0U;
    if (!detail::read_pod(data, offset, d_cnt) || d_cnt > kMaxInfraItemsPerFamily) {
        return false;
    }
    parsed.doors.reserve(d_cnt);
    for (std::uint32_t i = 0U; i < d_cnt; ++i) {
        DoorModel d;
        std::uint64_t did = 0U;
        std::uint64_t fid = 0U;
        double w = 0.0;
        std::uint8_t fr = 0U;
        if (!detail::read_pod(data, offset, did) || !detail::read_pod(data, offset, fid) ||
            !detail::read_bounded_string(data, offset, d.label, kMaxInfraLabelBytes) ||
            !detail::read_pod(data, offset, d.position.x) ||
            !detail::read_pod(data, offset, d.position.y) ||
            !detail::read_pod(data, offset, w) ||
            !deserialize_space_ref(data, offset, d.space_a) ||
            !deserialize_space_ref(data, offset, d.space_b) ||
            !detail::read_pod(data, offset, fr)) {
            return false;
        }
        d.id = DoorId(did);
        d.floor_id = domain::ids::FloorId(fid);
        d.width = units::Distance(w);
        d.fire_rated = (fr != 0U);
        parsed.doors.push_back(std::move(d));
    }

    std::uint32_t w_cnt = 0U;
    if (!detail::read_pod(data, offset, w_cnt) || w_cnt > kMaxInfraItemsPerFamily) {
        return false;
    }
    parsed.windows.reserve(w_cnt);
    for (std::uint32_t i = 0U; i < w_cnt; ++i) {
        WindowModel w;
        std::uint64_t wid = 0U;
        std::uint64_t fid = 0U;
        std::uint64_t rid = 0U;
        double width = 0.0;
        double sill = 0.0;
        std::uint8_t ec = 0U;
        if (!detail::read_pod(data, offset, wid) || !detail::read_pod(data, offset, fid) ||
            !detail::read_pod(data, offset, rid) ||
            !detail::read_pod(data, offset, w.position.x) ||
            !detail::read_pod(data, offset, w.position.y) ||
            !detail::read_pod(data, offset, width) || !detail::read_pod(data, offset, sill) ||
            !detail::read_pod(data, offset, ec)) {
            return false;
        }
        w.id = WindowId(wid);
        w.floor_id = domain::ids::FloorId(fid);
        w.room_id = domain::ids::RoomId(rid);
        w.width = units::Distance(width);
        w.sill_height = units::Distance(sill);
        w.egress_capable = (ec != 0U);
        parsed.windows.push_back(std::move(w));
    }

    std::uint32_t s_cnt = 0U;
    if (!detail::read_pod(data, offset, s_cnt) || s_cnt > kMaxInfraItemsPerFamily) {
        return false;
    }
    parsed.staircases.reserve(s_cnt);
    for (std::uint32_t i = 0U; i < s_cnt; ++i) {
        StaircaseModel s;
        std::uint64_t sid = 0U;
        std::uint64_t bid = 0U;
        double w = 0.0;
        std::uint8_t enc = 0U;
        if (!detail::read_pod(data, offset, sid) || !detail::read_pod(data, offset, bid) ||
            !detail::read_bounded_string(data, offset, s.label, kMaxInfraLabelBytes) ||
            !detail::read_pod(data, offset, s.position.x) ||
            !detail::read_pod(data, offset, s.position.y) ||
            !detail::read_pod(data, offset, w) ||
            !deserialize_id_vec(data, offset, s.connected_floors) ||
            !detail::read_pod(data, offset, enc)) {
            return false;
        }
        s.id = domain::ids::StairId(sid);
        s.building_id = domain::ids::BuildingId(bid);
        s.width = units::Distance(w);
        s.enclosed = (enc != 0U);
        parsed.staircases.push_back(std::move(s));
    }

    std::uint32_t e_cnt = 0U;
    if (!detail::read_pod(data, offset, e_cnt) || e_cnt > kMaxInfraItemsPerFamily) {
        return false;
    }
    parsed.elevators.reserve(e_cnt);
    for (std::uint32_t i = 0U; i < e_cnt; ++i) {
        ElevatorModel e;
        std::uint64_t eid = 0U;
        std::uint64_t bid = 0U;
        double cw = 0.0;
        double ch = 0.0;
        std::uint8_t ff = 0U;
        if (!detail::read_pod(data, offset, eid) || !detail::read_pod(data, offset, bid) ||
            !detail::read_bounded_string(data, offset, e.label, kMaxInfraLabelBytes) ||
            !detail::read_pod(data, offset, e.position.x) ||
            !detail::read_pod(data, offset, e.position.y) ||
            !detail::read_pod(data, offset, cw) || !detail::read_pod(data, offset, ch) ||
            !deserialize_id_vec(data, offset, e.served_floors) ||
            !detail::read_pod(data, offset, ff)) {
            return false;
        }
        e.id = domain::ids::ElevatorId(eid);
        e.building_id = domain::ids::BuildingId(bid);
        e.cab_size = geometry::Size2D{units::Distance(cw), units::Distance(ch)};
        e.firefighter_service_capable = (ff != 0U);
        parsed.elevators.push_back(std::move(e));
    }

    std::uint32_t ex_cnt = 0U;
    if (!detail::read_pod(data, offset, ex_cnt) || ex_cnt > kMaxInfraItemsPerFamily) {
        return false;
    }
    parsed.exits.reserve(ex_cnt);
    for (std::uint32_t i = 0U; i < ex_cnt; ++i) {
        ExitModel ex;
        std::uint64_t xid = 0U;
        std::uint64_t fid = 0U;
        double w = 0.0;
        std::uint8_t le = 0U;
        if (!detail::read_pod(data, offset, xid) || !detail::read_pod(data, offset, fid) ||
            !detail::read_bounded_string(data, offset, ex.label, kMaxInfraLabelBytes) ||
            !detail::read_pod(data, offset, ex.position.x) ||
            !detail::read_pod(data, offset, ex.position.y) ||
            !detail::read_pod(data, offset, w) ||
            !deserialize_space_ref(data, offset, ex.connected_space) ||
            !detail::read_pod(data, offset, le)) {
            return false;
        }
        ex.id = domain::ids::ExitId(xid);
        ex.floor_id = domain::ids::FloorId(fid);
        ex.width = units::Distance(w);
        ex.leads_exterior = (le != 0U);
        parsed.exits.push_back(std::move(ex));
    }

    if (ver.minor == kInfrastructureContractVersion.minor && offset != data.size()) {
        return false;
    }

    *col = std::move(parsed);
    return true;
}

} // namespace firevision::building_state
