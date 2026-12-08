#include "firevision/building_state/building_identity.hpp"

#include <cmath>
#include <cstring>

namespace firevision::building_state {

namespace {

template <typename T>
void append_pod(std::vector<std::uint8_t>& out, const T& value) {
    const auto* raw = reinterpret_cast<const std::uint8_t*>(&value);
    out.insert(out.end(), raw, raw + sizeof(T));
}

bool append_bounded_string(std::vector<std::uint8_t>& out,
                           const std::string& str,
                           std::size_t max_bytes) {
    if (str.size() > max_bytes) {
        return false;
    }
    const auto len = static_cast<std::uint32_t>(str.size());
    append_pod(out, len);
    out.insert(out.end(), str.begin(), str.end());
    return true;
}

template <typename T>
bool read_pod(const std::vector<std::uint8_t>& data, std::size_t& offset, T& out) {
    if (offset + sizeof(T) > data.size()) {
        return false;
    }
    std::memcpy(&out, data.data() + offset, sizeof(T));
    offset += sizeof(T);
    return true;
}

bool read_bounded_string(const std::vector<std::uint8_t>& data,
                         std::size_t& offset,
                         std::string& out,
                         std::size_t max_bytes) {
    std::uint32_t len = 0U;
    if (!read_pod(data, offset, len)) {
        return false;
    }
    if (static_cast<std::size_t>(len) > max_bytes || offset + static_cast<std::size_t>(len) > data.size()) {
        return false;
    }
    out.assign(reinterpret_cast<const char*>(data.data() + offset), static_cast<std::size_t>(len));
    offset += static_cast<std::size_t>(len);
    return true;
}

bool is_finite_point(const geometry::Point3D& pt) noexcept {
    return std::isfinite(pt.x) && std::isfinite(pt.y) && std::isfinite(pt.z);
}

} // namespace

BuildingIdentityValidator::BuildingIdentityValidator() = default;

void BuildingIdentityValidator::add_rule(const validation::ValidationRule<BuildingIdentity>& rule) {
    custom_rules_.push_back(&rule);
}

validation::ValidationReport BuildingIdentityValidator::validate(
    const BuildingIdentity& subject,
    const validation::ValidationContext& context) const {
    validation::ValidationReport report;

    report.add(validation::ValidationResult{
        subject.id.is_valid(), "BuildingIdValid",
        subject.id.is_valid() ? "ok" : "BuildingId must be non-zero"});

    const bool name_ok = !subject.name.empty() && subject.name.size() <= kMaxBuildingNameBytes;
    report.add(validation::ValidationResult{
        name_ok, "BuildingNameValid",
        name_ok ? "ok" : "Building name must be non-empty and <= 128 bytes"});

    const bool class_ok = subject.classification != BuildingClassification::Unspecified;
    report.add(validation::ValidationResult{
        class_ok, "BuildingClassificationSpecified",
        class_ok ? "ok" : "BuildingClassification must be specified"});

    const bool site_ok = !subject.site.site_id.empty() &&
                         subject.site.site_id.size() <= kMaxMetadataFieldBytes &&
                         subject.site.street_address.size() <= kMaxMetadataFieldBytes &&
                         subject.site.city.size() <= kMaxMetadataFieldBytes &&
                         subject.site.postal_code.size() <= kMaxMetadataFieldBytes;
    report.add(validation::ValidationResult{
        site_ok, "SiteMetadataValid",
        site_ok ? "ok" : "site_id must be non-empty and all site fields <= 128 bytes"});

    const bool floor_count_ok = subject.declared_floor_count >= 1U;
    report.add(validation::ValidationResult{
        floor_count_ok, "DeclaredFloorCountPositive",
        floor_count_ok ? "ok" : "declared_floor_count must be >= 1"});

    const bool frame_ok =
        is_finite_point(subject.reference_frame.world_origin.point) &&
        std::isfinite(subject.reference_frame.elevation_offset.value());
    report.add(validation::ValidationResult{
        frame_ok, "ReferenceFrameFinite",
        frame_ok ? "ok" : "Reference frame origin and elevation_offset must be finite"});

    const bool prov_ok =
        !subject.provenance.source_id.empty() &&
        subject.provenance.source_id.size() <= kMaxMetadataFieldBytes &&
        subject.provenance.kind != ProvenanceKind::Unspecified;
    report.add(validation::ValidationResult{
        prov_ok, "ProvenanceValid",
        prov_ok ? "ok" : "provenance source_id and kind must be specified"});

    for (const auto* rule : custom_rules_) {
        if (rule != nullptr) {
            report.add(rule->evaluate(subject, context));
        }
    }

    return report;
}

std::vector<std::uint8_t> BuildingIdentitySerializer::serialize_bytes(
    const serialization::Serializable& obj) const {
    const auto* identity = dynamic_cast<const BuildingIdentity*>(&obj);
    if (identity == nullptr) {
        return {};
    }

    std::vector<std::uint8_t> out;
    out.reserve(256U);

    append_pod(out, kBuildingIdentityMagic);
    const auto ver = identity->schema_version();
    append_pod(out, ver.major);
    append_pod(out, ver.minor);
    append_pod(out, ver.patch);

    const std::uint64_t raw_id = identity->id.value();
    append_pod(out, raw_id);

    if (!append_bounded_string(out, identity->name, kMaxBuildingNameBytes)) {
        return {};
    }

    const auto cls = static_cast<std::uint8_t>(identity->classification);
    append_pod(out, cls);

    if (!append_bounded_string(out, identity->site.site_id, kMaxMetadataFieldBytes) ||
        !append_bounded_string(out, identity->site.street_address, kMaxMetadataFieldBytes) ||
        !append_bounded_string(out, identity->site.city, kMaxMetadataFieldBytes) ||
        !append_bounded_string(out, identity->site.postal_code, kMaxMetadataFieldBytes)) {
        return {};
    }

    const auto frame = static_cast<std::uint8_t>(identity->reference_frame.frame);
    append_pod(out, frame);
    append_pod(out, identity->reference_frame.world_origin.point.x);
    append_pod(out, identity->reference_frame.world_origin.point.y);
    append_pod(out, identity->reference_frame.world_origin.point.z);
    const double elev = identity->reference_frame.elevation_offset.value();
    append_pod(out, elev);

    append_pod(out, identity->declared_floor_count);

    if (!append_bounded_string(out, identity->provenance.source_id, kMaxMetadataFieldBytes)) {
        return {};
    }
    const auto prov_kind = static_cast<std::uint8_t>(identity->provenance.kind);
    append_pod(out, prov_kind);
    const std::uint64_t rec_ns = identity->provenance.recorded_at.nanoseconds();
    const auto rec_dom = static_cast<std::uint8_t>(identity->provenance.recorded_at.domain());
    append_pod(out, rec_ns);
    append_pod(out, rec_dom);
    append_pod(out, identity->provenance.map_revision);

    return out;
}

bool BuildingIdentitySerializer::deserialize_bytes(const std::vector<std::uint8_t>& data,
                                                   serialization::Serializable& out_obj) const {
    auto* identity = dynamic_cast<BuildingIdentity*>(&out_obj);
    if (identity == nullptr) {
        return false;
    }

    std::size_t offset = 0U;
    std::uint32_t magic = 0U;
    serialization::ContractVersion ver{};
    if (!read_pod(data, offset, magic) || magic != kBuildingIdentityMagic) {
        return false;
    }
    if (!read_pod(data, offset, ver.major) || !read_pod(data, offset, ver.minor) ||
        !read_pod(data, offset, ver.patch)) {
        return false;
    }
    if (!ver.is_forward_compatible_with(kBuildingIdentityContractVersion)) {
        return false;
    }

    BuildingIdentity parsed;
    std::uint64_t raw_id = 0U;
    if (!read_pod(data, offset, raw_id)) {
        return false;
    }
    parsed.id = domain::ids::BuildingId(raw_id);

    if (!read_bounded_string(data, offset, parsed.name, kMaxBuildingNameBytes)) {
        return false;
    }

    std::uint8_t cls = 0U;
    if (!read_pod(data, offset, cls) ||
        cls > static_cast<std::uint8_t>(BuildingClassification::CriticalInfrastructure)) {
        return false;
    }
    parsed.classification = static_cast<BuildingClassification>(cls);

    if (!read_bounded_string(data, offset, parsed.site.site_id, kMaxMetadataFieldBytes) ||
        !read_bounded_string(data, offset, parsed.site.street_address, kMaxMetadataFieldBytes) ||
        !read_bounded_string(data, offset, parsed.site.city, kMaxMetadataFieldBytes) ||
        !read_bounded_string(data, offset, parsed.site.postal_code, kMaxMetadataFieldBytes)) {
        return false;
    }

    std::uint8_t frame = 0U;
    double ox = 0.0;
    double oy = 0.0;
    double oz = 0.0;
    double elev = 0.0;
    if (!read_pod(data, offset, frame) ||
        frame > static_cast<std::uint8_t>(geometry::CoordinateFrame::Grid) ||
        !read_pod(data, offset, ox) || !read_pod(data, offset, oy) ||
        !read_pod(data, offset, oz) || !read_pod(data, offset, elev)) {
        return false;
    }
    parsed.reference_frame.frame = static_cast<geometry::CoordinateFrame>(frame);
    parsed.reference_frame.world_origin = geometry::WorldCoordinate{geometry::Point3D{ox, oy, oz}};
    parsed.reference_frame.elevation_offset = units::Distance(elev);

    if (!read_pod(data, offset, parsed.declared_floor_count)) {
        return false;
    }

    if (!read_bounded_string(data, offset, parsed.provenance.source_id, kMaxMetadataFieldBytes)) {
        return false;
    }
    std::uint8_t prov_kind = 0U;
    std::uint64_t rec_ns = 0U;
    std::uint8_t rec_dom = 0U;
    if (!read_pod(data, offset, prov_kind) ||
        prov_kind > static_cast<std::uint8_t>(ProvenanceKind::SyntheticDemo) ||
        !read_pod(data, offset, rec_ns) || !read_pod(data, offset, rec_dom) ||
        rec_dom > static_cast<std::uint8_t>(time::ClockDomain::System) ||
        !read_pod(data, offset, parsed.provenance.map_revision)) {
        return false;
    }
    parsed.provenance.kind = static_cast<ProvenanceKind>(prov_kind);
    parsed.provenance.recorded_at =
        time::Timestamp(rec_ns, static_cast<time::ClockDomain>(rec_dom));

    if (ver.minor == kBuildingIdentityContractVersion.minor && offset != data.size()) {
        return false;
    }

    *identity = std::move(parsed);
    return true;
}

} // namespace firevision::building_state
