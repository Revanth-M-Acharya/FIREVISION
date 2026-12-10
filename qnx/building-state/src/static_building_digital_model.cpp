#include "firevision/building_state/static_building_digital_model.hpp"

#include "binary_codec_helpers.hpp"

namespace firevision::building_state {

namespace {

inline constexpr std::size_t kMaxSectionBytes = 16U * 1024U * 1024U;

bool append_section(std::vector<std::uint8_t>& out, const std::vector<std::uint8_t>& section) {
    if (section.empty() || section.size() > kMaxSectionBytes) {
        return false;
    }
    const auto len = static_cast<std::uint32_t>(section.size());
    detail::append_pod(out, len);
    out.insert(out.end(), section.begin(), section.end());
    return true;
}

bool read_section(const std::vector<std::uint8_t>& data,
                  std::size_t& offset,
                  std::vector<std::uint8_t>& out_section) {
    std::uint32_t len = 0U;
    if (!detail::read_pod(data, offset, len) || len == 0U ||
        static_cast<std::size_t>(len) > kMaxSectionBytes ||
        offset + static_cast<std::size_t>(len) > data.size()) {
        return false;
    }
    out_section.assign(data.begin() + static_cast<std::ptrdiff_t>(offset),
                       data.begin() + static_cast<std::ptrdiff_t>(offset + len));
    offset += static_cast<std::size_t>(len);
    return true;
}

} // namespace

StaticBuildingDigitalModel::StaticBuildingDigitalModel(const StaticBuildingDigitalModel&) = default;
StaticBuildingDigitalModel::StaticBuildingDigitalModel(StaticBuildingDigitalModel&&) noexcept =
    default;
StaticBuildingDigitalModel& StaticBuildingDigitalModel::operator=(
    const StaticBuildingDigitalModel&) = default;
StaticBuildingDigitalModel& StaticBuildingDigitalModel::operator=(
    StaticBuildingDigitalModel&&) noexcept = default;
StaticBuildingDigitalModel::~StaticBuildingDigitalModel() = default;

domain::BuildingState StaticBuildingDigitalModel::to_domain_building_state() const {
    domain::BuildingState bs;
    bs.version = model_.identity.provenance.map_revision;
    bs.building = model_.identity.to_domain_building();

    bs.floors.reserve(model_.floors.floors.size());
    for (const auto& f : model_.floors.floors) {
        bs.floors.push_back(f.to_domain_floor());
    }

    bs.rooms.reserve(model_.rooms.rooms.size());
    for (const auto& r : model_.rooms.rooms) {
        bs.rooms.push_back(r.to_domain_room());
    }

    bs.zones.reserve(model_.zones.zones.size());
    for (const auto& z : model_.zones.zones) {
        bs.zones.push_back(z.to_domain_zone());
    }

    bs.exits.reserve(model_.infrastructure.exits.size());
    for (const auto& ex : model_.infrastructure.exits) {
        bs.exits.push_back(domain::Exit{
            ex.id, ex.floor_id,
            domain::Coordinate3D{ex.position.x, ex.position.y, 0.0},
            false}); // Static model never implies live passability
    }

    bs.staircases.reserve(model_.infrastructure.staircases.size());
    for (const auto& st : model_.infrastructure.staircases) {
        bs.staircases.push_back(domain::Staircase{st.id, st.building_id, st.connected_floors, false});
    }

    bs.elevators.reserve(model_.infrastructure.elevators.size());
    for (const auto& el : model_.infrastructure.elevators) {
        bs.elevators.push_back(domain::Elevator{el.id, el.building_id, el.served_floors, false});
    }

    return bs;
}

core::Result<StaticBuildingDigitalModel> StaticBuildingDigitalModelFactory::create(
    const StaticBuildingModel& model,
    const validation::ValidationContext& context) {
    const StaticBuildingValidator validator;
    StaticValidationReport report = validator.validate(model, context);
    if (!report.is_valid()) {
        std::string details = "StaticBuildingModel validation failed with " +
                              std::to_string(report.error_count()) + " error(s)";
        const std::string formatted = report.format_errors();
        if (!formatted.empty()) {
            details += ":\n" + formatted;
        }
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed, std::move(details));
    }

    auto graph_res =
        BuildingGraphBuilder::build(model.floors, model.rooms, model.infrastructure);
    if (!graph_res.ok()) {
        return graph_res.status();
    }

    StaticBuildingDigitalModel out;
    out.model_ = model;
    out.graph_ = std::move(graph_res.value());
    out.report_ = std::move(report);
    return out;
}

std::vector<std::uint8_t> StaticBuildingDigitalModelSerializer::serialize_bytes(
    const serialization::Serializable& obj) const {
    const auto* dm = dynamic_cast<const StaticBuildingDigitalModel*>(&obj);
    if (dm == nullptr) {
        return {};
    }

    const BuildingIdentitySerializer id_ser;
    const FloorCollectionSerializer fl_ser;
    const RoomCollectionSerializer rm_ser;
    const InfrastructureSerializer in_ser;
    const ZoneCollectionSerializer zn_ser;

    std::vector<std::uint8_t> out;
    out.reserve(1024U);

    detail::append_pod(out, kStaticDigitalModelMagic);
    const auto ver = dm->schema_version();
    detail::append_pod(out, ver.major);
    detail::append_pod(out, ver.minor);
    detail::append_pod(out, ver.patch);

    if (!append_section(out, id_ser.serialize_bytes(dm->model_.identity)) ||
        !append_section(out, fl_ser.serialize_bytes(dm->model_.floors)) ||
        !append_section(out, rm_ser.serialize_bytes(dm->model_.rooms)) ||
        !append_section(out, in_ser.serialize_bytes(dm->model_.infrastructure)) ||
        !append_section(out, zn_ser.serialize_bytes(dm->model_.zones))) {
        return {};
    }

    return out;
}

bool StaticBuildingDigitalModelSerializer::deserialize_bytes(
    const std::vector<std::uint8_t>& data,
    serialization::Serializable& out_obj) const {
    auto* dm = dynamic_cast<StaticBuildingDigitalModel*>(&out_obj);
    if (dm == nullptr) {
        return false;
    }

    std::size_t offset = 0U;
    std::uint32_t magic = 0U;
    serialization::ContractVersion ver{};
    if (!detail::read_pod(data, offset, magic) || magic != kStaticDigitalModelMagic) {
        return false;
    }
    if (!detail::read_pod(data, offset, ver.major) ||
        !detail::read_pod(data, offset, ver.minor) ||
        !detail::read_pod(data, offset, ver.patch) ||
        !ver.is_forward_compatible_with(kStaticDigitalModelContractVersion)) {
        return false;
    }

    std::vector<std::uint8_t> id_sec;
    std::vector<std::uint8_t> fl_sec;
    std::vector<std::uint8_t> rm_sec;
    std::vector<std::uint8_t> in_sec;
    std::vector<std::uint8_t> zn_sec;
    if (!read_section(data, offset, id_sec) || !read_section(data, offset, fl_sec) ||
        !read_section(data, offset, rm_sec) || !read_section(data, offset, in_sec) ||
        !read_section(data, offset, zn_sec)) {
        return false;
    }

    if (ver.minor == kStaticDigitalModelContractVersion.minor && offset != data.size()) {
        return false;
    }

    StaticBuildingModel model;
    const BuildingIdentitySerializer id_ser;
    const FloorCollectionSerializer fl_ser;
    const RoomCollectionSerializer rm_ser;
    const InfrastructureSerializer in_ser;
    const ZoneCollectionSerializer zn_ser;

    if (!id_ser.deserialize_bytes(id_sec, model.identity) ||
        !fl_ser.deserialize_bytes(fl_sec, model.floors) ||
        !rm_ser.deserialize_bytes(rm_sec, model.rooms) ||
        !in_ser.deserialize_bytes(in_sec, model.infrastructure) ||
        !zn_ser.deserialize_bytes(zn_sec, model.zones)) {
        return false;
    }

    const auto created = StaticBuildingDigitalModelFactory::create(
        model, validation::ValidationContext{"Deserialization", "StaticBuildingDigitalModel"});
    if (!created.ok()) {
        return false;
    }

    *dm = created.value();
    return true;
}

} // namespace firevision::building_state
