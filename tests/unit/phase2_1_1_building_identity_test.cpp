#include "test_harness.hpp"

#include <limits>
#include <string>
#include <vector>

#include "firevision/building_state/building_identity.hpp"

namespace {

firevision::building_state::BuildingIdentity make_valid_building() {
    using namespace firevision;
    building_state::BuildingIdentity b;
    b.id = domain::ids::BuildingId(101U);
    b.name = "Synthetic Command Tower";
    b.classification = building_state::BuildingClassification::Commercial;
    b.site = building_state::SiteMetadata{"site-01", "100 Training Way", "Testville", "00000"};
    b.reference_frame = building_state::ReferenceFrameMetadata{
        geometry::CoordinateFrame::Building,
        geometry::WorldCoordinate{geometry::Point3D{12.5, -4.0, 0.0}},
        units::Distance(1.2)};
    b.declared_floor_count = 5U;
    b.provenance = building_state::ValueProvenance{
        "map-import-01",
        building_state::ProvenanceKind::SyntheticDemo,
        time::Timestamp(1700000000000000000ULL, time::ClockDomain::System),
        3U};
    return b;
}

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::building_state;

    BuildingIdentityValidator validator;
    const validation::ValidationContext ctx{"BuildingStateEngine", "BuildingIdentity"};
    BuildingIdentitySerializer serializer;

    // 1. Valid construction & validation.
    const BuildingIdentity valid = make_valid_building();
    FV_ASSERT(validator.validate(valid, ctx).is_valid());
    FV_ASSERT(valid.to_domain_building().id == valid.id);
    FV_ASSERT(valid.to_domain_building().floor_count == 5U);

    // 2. Optional site address fields may be omitted when site_id is present.
    BuildingIdentity minimal_site = valid;
    minimal_site.site.street_address.clear();
    minimal_site.site.city.clear();
    minimal_site.site.postal_code.clear();
    FV_ASSERT(validator.validate(minimal_site, ctx).is_valid());

    // 3. Required-field rejections.
    {
        BuildingIdentity bad = valid;
        bad.id = domain::ids::BuildingId(0U);
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        BuildingIdentity bad = valid;
        bad.name.clear();
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        BuildingIdentity bad = valid;
        bad.classification = BuildingClassification::Unspecified;
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        BuildingIdentity bad = valid;
        bad.site.site_id.clear();
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        BuildingIdentity bad = valid;
        bad.declared_floor_count = 0U;
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        BuildingIdentity bad = valid;
        bad.provenance.source_id.clear();
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        BuildingIdentity bad = valid;
        bad.reference_frame.world_origin.point.x = std::numeric_limits<double>::quiet_NaN();
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }

    // 4. Identity vs. value equality semantics.
    BuildingIdentity renamed = valid;
    renamed.name = "Renamed Tower";
    FV_ASSERT(valid.same_identity(renamed));
    FV_ASSERT(valid != renamed);
    FV_ASSERT(!BuildingIdentity{}.same_identity(BuildingIdentity{}));

    // 5. Boundary: 128-byte name valid, 129-byte name rejected.
    {
        BuildingIdentity max_name = valid;
        max_name.name = std::string(kMaxBuildingNameBytes, 'A');
        FV_ASSERT(validator.validate(max_name, ctx).is_valid());
        FV_ASSERT(!serializer.serialize_bytes(max_name).empty());

        BuildingIdentity over_name = valid;
        over_name.name = std::string(kMaxBuildingNameBytes + 1U, 'A');
        FV_ASSERT(!validator.validate(over_name, ctx).is_valid());
        FV_ASSERT(serializer.serialize_bytes(over_name).empty());
    }

    // 6. Serialization round trip & malformed input rejection.
    const std::vector<std::uint8_t> bytes = serializer.serialize_bytes(valid);
    FV_ASSERT(!bytes.empty());

    BuildingIdentity restored;
    FV_ASSERT(serializer.deserialize_bytes(bytes, restored));
    FV_ASSERT(restored == valid);

    // Truncated buffer rejected.
    std::vector<std::uint8_t> truncated(bytes.begin(), bytes.begin() + 12);
    FV_ASSERT(!serializer.deserialize_bytes(truncated, restored));

    // Wrong magic rejected.
    std::vector<std::uint8_t> bad_magic = bytes;
    bad_magic[0] ^= 0xFFU;
    FV_ASSERT(!serializer.deserialize_bytes(bad_magic, restored));

    // Unsupported major version rejected.
    std::vector<std::uint8_t> bad_ver = bytes;
    bad_ver[4] = 99U;
    FV_ASSERT(!serializer.deserialize_bytes(bad_ver, restored));

    return 0;
}
