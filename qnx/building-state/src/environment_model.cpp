#include "firevision/building_state/environment_model.hpp"

#include <cmath>

#include "binary_codec_helpers.hpp"

namespace firevision::building_state {

namespace {

inline constexpr double kMinHazardAreaSqM = 1e-6;

const char* hazard_category_name(HazardCategory cat) noexcept {
    switch (cat) {
        case HazardCategory::Fire:
            return "fire";
        case HazardCategory::Smoke:
            return "smoke";
        case HazardCategory::Heat:
            return "heat";
        case HazardCategory::ToxicGas:
            return "toxic_gas";
        case HazardCategory::LowVisibility:
            return "low_visibility";
        case HazardCategory::Structural:
            return "structural";
        case HazardCategory::Other:
            return "other";
        case HazardCategory::Unspecified:
            return "unspecified";
    }
    return "unknown";
}

bool is_finite_point2d(const geometry::Point2D& pt) noexcept {
    return std::isfinite(pt.x) && std::isfinite(pt.y);
}

bool is_valid_confidence(double c) noexcept {
    return std::isfinite(c) && c >= 0.0 && c <= 1.0;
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

const FloorModel* find_floor(const StaticBuildingModel& m, domain::ids::FloorId fid) {
    for (const auto& f : m.floors.floors) {
        if (f.id == fid) {
            return &f;
        }
    }
    return nullptr;
}

const ZoneModel* find_zone(const StaticBuildingModel& m, domain::ids::ZoneId zid) {
    for (const auto& z : m.zones.zones) {
        if (z.id == zid) {
            return &z;
        }
    }
    return nullptr;
}

bool zone_scalars_valid(const EnvironmentalZoneCondition& c) noexcept {
    return std::isfinite(c.temperature.value()) && c.temperature.value() >= 0.0 &&
           std::isfinite(c.smoke_density.value()) && c.smoke_density.value() >= 0.0 &&
           std::isfinite(c.gas_concentration.value()) && c.gas_concentration.value() >= 0.0 &&
           std::isfinite(c.visibility.value()) && c.visibility.value() >= 0.0 &&
           std::isfinite(c.humidity.value()) && c.humidity.value() >= 0.0 &&
           c.humidity.value() <= 100.0 &&
           std::isfinite(c.pressure.value()) && c.pressure.value() >= 0.0;
}

bool validate_meta_fields(const DynamicObservationMeta& meta) noexcept {
    return !meta.source_id.empty() && meta.source_id.size() <= kMaxEnvStringBytes &&
           meta.provenance != ProvenanceKind::Unspecified &&
           is_valid_confidence(meta.confidence);
}

void serialize_env_meta(std::vector<std::uint8_t>& out, const DynamicObservationMeta& meta, bool& ok) {
    if (!detail::append_bounded_string(out, meta.source_id, kMaxEnvStringBytes)) {
        ok = false;
        return;
    }
    detail::append_pod(out, static_cast<std::uint8_t>(meta.provenance));
    detail::append_pod(out, static_cast<std::uint8_t>(meta.epistemic));
    detail::append_pod(out, meta.confidence);
    detail::append_pod(out, meta.event_time.nanoseconds());
    detail::append_pod(out, static_cast<std::uint8_t>(meta.event_time.domain()));
    detail::append_pod(out, meta.receive_time.nanoseconds());
    detail::append_pod(out, static_cast<std::uint8_t>(meta.receive_time.domain()));
    detail::append_pod(out, meta.evidence_id);
}

bool deserialize_env_meta(const std::vector<std::uint8_t>& data,
                          std::size_t& offset,
                          DynamicObservationMeta& meta) {
    std::uint8_t prov = 0U;
    std::uint8_t ep = 0U;
    std::uint64_t ev_ns = 0U;
    std::uint8_t ev_dom = 0U;
    std::uint64_t rx_ns = 0U;
    std::uint8_t rx_dom = 0U;
    if (!detail::read_bounded_string(data, offset, meta.source_id, kMaxEnvStringBytes) ||
        !detail::read_pod(data, offset, prov) ||
        prov > static_cast<std::uint8_t>(ProvenanceKind::SyntheticDemo) ||
        !detail::read_pod(data, offset, ep) ||
        ep > static_cast<std::uint8_t>(EpistemicLabel::Simulated) ||
        !detail::read_pod(data, offset, meta.confidence) ||
        !detail::read_pod(data, offset, ev_ns) || !detail::read_pod(data, offset, ev_dom) ||
        ev_dom > static_cast<std::uint8_t>(time::ClockDomain::System) ||
        !detail::read_pod(data, offset, rx_ns) || !detail::read_pod(data, offset, rx_dom) ||
        rx_dom > static_cast<std::uint8_t>(time::ClockDomain::System) ||
        !detail::read_pod(data, offset, meta.evidence_id)) {
        return false;
    }
    meta.provenance = static_cast<ProvenanceKind>(prov);
    meta.epistemic = static_cast<EpistemicLabel>(ep);
    meta.event_time = time::Timestamp(ev_ns, static_cast<time::ClockDomain>(ev_dom));
    meta.receive_time = time::Timestamp(rx_ns, static_cast<time::ClockDomain>(rx_dom));
    return true;
}

void apply_stale_check(DynamicObservationMeta& meta,
                       const time::Timestamp& now,
                       const time::Duration& limit) noexcept {
    if (meta.epistemic == EpistemicLabel::Unknown ||
        meta.epistemic == EpistemicLabel::Invalid) {
        return;
    }
    if (now.elapsed_since(meta.receive_time) > limit) {
        meta.epistemic = EpistemicLabel::Stale;
    }
}

} // namespace

HazardRegion::HazardRegion(const HazardRegion& other)
    : id(other.id),
      floor_id(other.floor_id),
      zone_id(other.zone_id),
      category(other.category),
      source_kind(other.source_kind),
      intensity(other.intensity),
      meta(other.meta) {
    detail::copy_vector_bounded(footprint.vertices, other.footprint.vertices);
}

HazardRegion& HazardRegion::operator=(const HazardRegion& other) {
    if (this == &other) {
        return *this;
    }
    HazardRegion copy(other);
    *this = std::move(copy);
    return *this;
}

EnvironmentSnapshot::EnvironmentSnapshot(const EnvironmentSnapshot& other)
    : building_id(other.building_id), version(other.version), captured_at(other.captured_at) {
    detail::copy_vector_bounded(zone_conditions, other.zone_conditions);
    detail::copy_vector_bounded(hazard_regions, other.hazard_regions);
}

EnvironmentSnapshot& EnvironmentSnapshot::operator=(const EnvironmentSnapshot& other) {
    if (this == &other) {
        return *this;
    }
    EnvironmentSnapshot copy(other);
    *this = std::move(copy);
    return *this;
}

domain::Hazard HazardRegion::to_domain_hazard() const {
    return domain::Hazard{id, zone_id, hazard_category_name(category), intensity,
                          domain::Confidence{meta.confidence}};
}

EnvironmentModelTracker::EnvironmentModelTracker(
    const StaticBuildingDigitalModel& static_model,
    time::Duration freshness_limit)
    : static_model_(static_model), freshness_limit_(freshness_limit) {
    // Initialize every static zone with Unknown environmental state (never silently safe).
    for (const auto& z : static_model_.model().zones.zones) {
        EnvironmentalZoneCondition init;
        init.zone_id = z.id;
        init.floor_id = z.floor_id;
        init.source_kind = EnvironmentSourceKind::Unspecified;
        init.meta.epistemic = EpistemicLabel::Unknown;
        zone_conditions_[z.id] = std::move(init);
    }
}

core::Status EnvironmentModelTracker::update_zone_condition(EnvironmentalZoneCondition condition) {
    const auto* zn = find_zone(static_model_.model(), condition.zone_id);
    if (!condition.zone_id.is_valid() || zn == nullptr || zn->floor_id != condition.floor_id) {
        return core::Status::failure(core::ErrorCode::NotFound,
                                     "ZoneCondition references unknown ZoneId or mismatched FloorId");
    }
    if (condition.source_kind == EnvironmentSourceKind::Unspecified ||
        !zone_scalars_valid(condition) ||
        condition.gas_species.size() > kMaxEnvStringBytes ||
        !validate_meta_fields(condition.meta)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid EnvironmentalZoneCondition values or metadata");
    }

    if (condition.source_kind == EnvironmentSourceKind::Simulated ||
        condition.meta.provenance == ProvenanceKind::SyntheticDemo) {
        condition.source_kind = EnvironmentSourceKind::Simulated;
        condition.meta.provenance = ProvenanceKind::SyntheticDemo;
        if (condition.meta.epistemic == EpistemicLabel::Known) {
            condition.meta.epistemic = EpistemicLabel::Simulated;
        }
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (zone_conditions_.size() >= kMaxEnvironmentZones &&
        zone_conditions_.find(condition.zone_id) == zone_conditions_.end()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Environment zone capacity exceeded");
    }

    const auto it = zone_conditions_.find(condition.zone_id);
    if (it != zone_conditions_.end()) {
        const auto& prev = it->second;
        if (condition.meta.event_time < prev.meta.event_time) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Out-of-order zone condition event_time rejected");
        }
        // Distinct fresh sources disagreeing significantly on temperature or smoke -> Conflicting.
        if (prev.meta.epistemic != EpistemicLabel::Unknown &&
            prev.meta.epistemic != EpistemicLabel::Stale &&
            condition.meta.source_id != prev.meta.source_id &&
            (std::abs(condition.temperature.value() - prev.temperature.value()) > 10.0 ||
             std::abs(condition.smoke_density.value() - prev.smoke_density.value()) > 0.1)) {
            condition.meta.epistemic = EpistemicLabel::Conflicting;
        }
    }

    zone_conditions_[condition.zone_id] = std::move(condition);
    ++version_;
    return core::Status::success();
}

core::Status EnvironmentModelTracker::update_hazard_region(HazardRegion region) {
    const auto* fl = find_floor(static_model_.model(), region.floor_id);
    if (!region.id.is_valid() || fl == nullptr) {
        return core::Status::failure(core::ErrorCode::NotFound,
                                     "HazardRegion references unknown FloorId");
    }
    if (region.zone_id.is_valid()) {
        const auto* zn = find_zone(static_model_.model(), region.zone_id);
        if (zn == nullptr || zn->floor_id != region.floor_id) {
            return core::Status::failure(core::ErrorCode::NotFound,
                                         "HazardRegion ZoneId missing or on wrong floor");
        }
    }
    if (region.category == HazardCategory::Unspecified ||
        region.source_kind == EnvironmentSourceKind::Unspecified ||
        !is_valid_confidence(region.intensity) || !validate_meta_fields(region.meta)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid HazardRegion fields or metadata");
    }

    bool poly_ok = region.footprint.vertices.size() >= 3U &&
                   region.footprint.vertices.size() <= kMaxPolygonVertices;
    if (poly_ok) {
        for (const auto& pt : region.footprint.vertices) {
            if (!is_finite_point2d(pt) || !point_in_rectangle(pt, fl->footprint)) {
                poly_ok = false;
                break;
            }
        }
    }
    if (!poly_ok || polygon_area_abs(region.footprint) <= kMinHazardAreaSqM) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "HazardRegion polygon invalid or outside floor footprint");
    }

    if (region.source_kind == EnvironmentSourceKind::Simulated ||
        region.meta.provenance == ProvenanceKind::SyntheticDemo) {
        region.source_kind = EnvironmentSourceKind::Simulated;
        region.meta.provenance = ProvenanceKind::SyntheticDemo;
        if (region.meta.epistemic == EpistemicLabel::Known) {
            region.meta.epistemic = EpistemicLabel::Simulated;
        }
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (hazard_regions_.size() >= kMaxHazardRegions &&
        hazard_regions_.find(region.id) == hazard_regions_.end()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "HazardRegion capacity exceeded");
    }

    const auto it = hazard_regions_.find(region.id);
    if (it != hazard_regions_.end()) {
        const auto& prev = it->second;
        if (region.meta.event_time < prev.meta.event_time) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Out-of-order hazard region event_time rejected");
        }
        if (prev.meta.epistemic != EpistemicLabel::Unknown &&
            prev.meta.epistemic != EpistemicLabel::Stale &&
            region.meta.source_id != prev.meta.source_id &&
            region.category != prev.category) {
            region.meta.epistemic = EpistemicLabel::Conflicting;
        }
    }

    hazard_regions_[region.id] = std::move(region);
    ++version_;
    return core::Status::success();
}

core::Status EnvironmentModelTracker::restore_snapshot(const EnvironmentSnapshot& snapshot) {
    const EnvironmentValidator val(&static_model_);
    const auto rep = val.validate(
        snapshot, validation::ValidationContext{"Restore", "EnvironmentSnapshot"});
    if (!rep.is_valid()) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "Environment snapshot validation failed on restore");
    }
    std::lock_guard<std::mutex> lock(mutex_);
    zone_conditions_.clear();
    hazard_regions_.clear();
    for (const auto& zc : snapshot.zone_conditions) {
        zone_conditions_[zc.zone_id] = zc;
    }
    for (const auto& hr : snapshot.hazard_regions) {
        hazard_regions_[hr.id] = hr;
    }
    version_ = snapshot.version;
    return core::Status::success();
}

EnvironmentSnapshot EnvironmentModelTracker::snapshot(const time::Timestamp& now) const {
    std::lock_guard<std::mutex> lock(mutex_);
    EnvironmentSnapshot snap;
    snap.building_id = static_model_.model().identity.id;
    snap.version = version_;
    snap.captured_at = now;

    for (const auto& [id, zc] : zone_conditions_) {
        EnvironmentalZoneCondition copy = zc;
        apply_stale_check(copy.meta, now, freshness_limit_);
        snap.zone_conditions.push_back(std::move(copy));
    }
    for (const auto& [id, hr] : hazard_regions_) {
        HazardRegion copy = hr;
        apply_stale_check(copy.meta, now, freshness_limit_);
        snap.hazard_regions.push_back(std::move(copy));
    }
    return snap;
}

std::uint64_t EnvironmentModelTracker::current_version() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return version_;
}

std::optional<EnvironmentalZoneCondition> EnvironmentModelTracker::find_zone_condition(
    domain::ids::ZoneId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = zone_conditions_.find(id);
    return (it != zone_conditions_.end())
               ? std::optional<EnvironmentalZoneCondition>(it->second)
               : std::nullopt;
}

std::optional<HazardRegion> EnvironmentModelTracker::find_hazard(
    domain::ids::HazardId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = hazard_regions_.find(id);
    return (it != hazard_regions_.end()) ? std::optional<HazardRegion>(it->second) : std::nullopt;
}

EnvironmentValidator::EnvironmentValidator(
    const StaticBuildingDigitalModel* static_model) noexcept
    : static_model_(static_model) {}

void EnvironmentValidator::add_rule(
    const validation::ValidationRule<EnvironmentSnapshot>& rule) {
    custom_rules_.push_back(&rule);
}

validation::ValidationReport EnvironmentValidator::validate(
    const EnvironmentSnapshot& subject,
    const validation::ValidationContext& context) const {
    validation::ValidationReport report;

    report.add(validation::ValidationResult{
        subject.building_id.is_valid(), "BuildingIdValid",
        subject.building_id.is_valid() ? "ok" : "EnvironmentSnapshot building_id invalid"});

    for (std::size_t i = 0U; i < subject.zone_conditions.size(); ++i) {
        const auto& zc = subject.zone_conditions[i];
        const bool ok = zc.zone_id.is_valid() && zc.floor_id.is_valid() &&
                        zone_scalars_valid(zc) && is_valid_confidence(zc.meta.confidence) &&
                        (static_model_ == nullptr ||
                         find_zone(static_model_->model(), zc.zone_id) != nullptr);
        report.add(validation::ValidationResult{
            ok, "ZoneConditionValid[" + std::to_string(i) + "]",
            ok ? "ok" : "Invalid EnvironmentalZoneCondition"});
    }

    for (std::size_t i = 0U; i < subject.hazard_regions.size(); ++i) {
        const auto& hr = subject.hazard_regions[i];
        const bool ok = hr.id.is_valid() && hr.floor_id.is_valid() &&
                        hr.category != HazardCategory::Unspecified &&
                        is_valid_confidence(hr.intensity) &&
                        is_valid_confidence(hr.meta.confidence) &&
                        polygon_area_abs(hr.footprint) > kMinHazardAreaSqM &&
                        (static_model_ == nullptr ||
                         find_floor(static_model_->model(), hr.floor_id) != nullptr);
        report.add(validation::ValidationResult{
            ok, "HazardRegionValid[" + std::to_string(i) + "]",
            ok ? "ok" : "Invalid HazardRegion"});
    }

    for (const auto* rule : custom_rules_) {
        if (rule != nullptr) {
            report.add(rule->evaluate(subject, context));
        }
    }
    return report;
}

std::vector<std::uint8_t> EnvironmentSerializer::serialize_bytes(
    const serialization::Serializable& obj) const {
    const auto* snap = dynamic_cast<const EnvironmentSnapshot*>(&obj);
    if (snap == nullptr || snap->zone_conditions.size() > kMaxEnvironmentZones ||
        snap->hazard_regions.size() > kMaxHazardRegions) {
        return {};
    }

    std::vector<std::uint8_t> out;
    out.reserve(512U);
    bool ok = true;

    detail::append_pod(out, kEnvironmentModelMagic);
    const auto ver = snap->schema_version();
    detail::append_pod(out, ver.major);
    detail::append_pod(out, ver.minor);
    detail::append_pod(out, ver.patch);

    detail::append_pod(out, snap->building_id.value());
    detail::append_pod(out, snap->version);
    detail::append_pod(out, snap->captured_at.nanoseconds());
    detail::append_pod(out, static_cast<std::uint8_t>(snap->captured_at.domain()));

    detail::append_pod(out, static_cast<std::uint32_t>(snap->zone_conditions.size()));
    for (const auto& zc : snap->zone_conditions) {
        detail::append_pod(out, zc.zone_id.value());
        detail::append_pod(out, zc.floor_id.value());
        detail::append_pod(out, static_cast<std::uint8_t>(zc.source_kind));
        detail::append_pod(out, zc.temperature.value());
        detail::append_pod(out, zc.smoke_density.value());
        detail::append_pod(out, zc.gas_concentration.value());
        detail::append_pod(out, zc.visibility.value());
        detail::append_pod(out, zc.humidity.value());
        detail::append_pod(out, zc.pressure.value());
        if (!detail::append_bounded_string(out, zc.gas_species, kMaxEnvStringBytes)) {
            return {};
        }
        serialize_env_meta(out, zc.meta, ok);
    }

    detail::append_pod(out, static_cast<std::uint32_t>(snap->hazard_regions.size()));
    for (const auto& hr : snap->hazard_regions) {
        if (hr.footprint.vertices.size() > kMaxPolygonVertices) {
            return {};
        }
        detail::append_pod(out, hr.id.value());
        detail::append_pod(out, hr.floor_id.value());
        detail::append_pod(out, hr.zone_id.value());
        detail::append_pod(out, static_cast<std::uint8_t>(hr.category));
        detail::append_pod(out, static_cast<std::uint8_t>(hr.source_kind));
        detail::append_pod(out, static_cast<std::uint32_t>(hr.footprint.vertices.size()));
        for (const auto& pt : hr.footprint.vertices) {
            detail::append_pod(out, pt.x);
            detail::append_pod(out, pt.y);
        }
        detail::append_pod(out, hr.intensity);
        serialize_env_meta(out, hr.meta, ok);
    }

    return ok ? out : std::vector<std::uint8_t>{};
}

bool EnvironmentSerializer::deserialize_bytes(const std::vector<std::uint8_t>& data,
                                              serialization::Serializable& out_obj) const {
    auto* snap = dynamic_cast<EnvironmentSnapshot*>(&out_obj);
    if (snap == nullptr) {
        return false;
    }

    std::size_t offset = 0U;
    std::uint32_t magic = 0U;
    serialization::ContractVersion ver{};
    if (!detail::read_pod(data, offset, magic) || magic != kEnvironmentModelMagic) {
        return false;
    }
    if (!detail::read_pod(data, offset, ver.major) ||
        !detail::read_pod(data, offset, ver.minor) ||
        !detail::read_pod(data, offset, ver.patch) ||
        !ver.is_forward_compatible_with(kEnvironmentModelContractVersion)) {
        return false;
    }

    EnvironmentSnapshot parsed;
    std::uint64_t bid = 0U;
    std::uint64_t cap_ns = 0U;
    std::uint8_t cap_dom = 0U;
    if (!detail::read_pod(data, offset, bid) || !detail::read_pod(data, offset, parsed.version) ||
        !detail::read_pod(data, offset, cap_ns) || !detail::read_pod(data, offset, cap_dom) ||
        cap_dom > static_cast<std::uint8_t>(time::ClockDomain::System)) {
        return false;
    }
    parsed.building_id = domain::ids::BuildingId(bid);
    parsed.captured_at = time::Timestamp(cap_ns, static_cast<time::ClockDomain>(cap_dom));

    std::uint32_t z_cnt = 0U;
    if (!detail::read_pod(data, offset, z_cnt) || z_cnt > kMaxEnvironmentZones) {
        return false;
    }
    parsed.zone_conditions.reserve(z_cnt);
    for (std::uint32_t i = 0U; i < z_cnt; ++i) {
        EnvironmentalZoneCondition zc;
        std::uint64_t zid = 0U;
        std::uint64_t fid = 0U;
        std::uint8_t sk = 0U;
        double temp = 0.0;
        double smoke = 0.0;
        double gas = 0.0;
        double vis = 0.0;
        double hum = 0.0;
        double pres = 0.0;
        if (!detail::read_pod(data, offset, zid) || !detail::read_pod(data, offset, fid) ||
            !detail::read_pod(data, offset, sk) ||
            sk > static_cast<std::uint8_t>(EnvironmentSourceKind::ManualReport) ||
            !detail::read_pod(data, offset, temp) || !detail::read_pod(data, offset, smoke) ||
            !detail::read_pod(data, offset, gas) || !detail::read_pod(data, offset, vis) ||
            !detail::read_pod(data, offset, hum) || !detail::read_pod(data, offset, pres) ||
            !detail::read_bounded_string(data, offset, zc.gas_species, kMaxEnvStringBytes) ||
            !deserialize_env_meta(data, offset, zc.meta)) {
            return false;
        }
        zc.zone_id = domain::ids::ZoneId(zid);
        zc.floor_id = domain::ids::FloorId(fid);
        zc.source_kind = static_cast<EnvironmentSourceKind>(sk);
        zc.temperature = units::Temperature(temp);
        zc.smoke_density = units::SmokeDensity(smoke);
        zc.gas_concentration = units::GasConcentration(gas);
        zc.visibility = units::Visibility(vis);
        zc.humidity = units::Humidity(hum);
        zc.pressure = units::Pressure(pres);
        parsed.zone_conditions.push_back(std::move(zc));
    }

    std::uint32_t h_cnt = 0U;
    if (!detail::read_pod(data, offset, h_cnt) || h_cnt > kMaxHazardRegions) {
        return false;
    }
    parsed.hazard_regions.reserve(h_cnt);
    for (std::uint32_t i = 0U; i < h_cnt; ++i) {
        HazardRegion hr;
        std::uint64_t hid = 0U;
        std::uint64_t fid = 0U;
        std::uint64_t zid = 0U;
        std::uint8_t cat = 0U;
        std::uint8_t sk = 0U;
        std::uint32_t v_cnt = 0U;
        if (!detail::read_pod(data, offset, hid) || !detail::read_pod(data, offset, fid) ||
            !detail::read_pod(data, offset, zid) || !detail::read_pod(data, offset, cat) ||
            cat > static_cast<std::uint8_t>(HazardCategory::Other) ||
            !detail::read_pod(data, offset, sk) ||
            sk > static_cast<std::uint8_t>(EnvironmentSourceKind::ManualReport) ||
            !detail::read_pod(data, offset, v_cnt) || v_cnt > kMaxPolygonVertices) {
            return false;
        }
        hr.id = domain::ids::HazardId(hid);
        hr.floor_id = domain::ids::FloorId(fid);
        hr.zone_id = domain::ids::ZoneId(zid);
        hr.category = static_cast<HazardCategory>(cat);
        hr.source_kind = static_cast<EnvironmentSourceKind>(sk);
        hr.footprint.vertices.reserve(v_cnt);
        for (std::uint32_t v = 0U; v < v_cnt; ++v) {
            geometry::Point2D pt{};
            if (!detail::read_pod(data, offset, pt.x) || !detail::read_pod(data, offset, pt.y)) {
                return false;
            }
            hr.footprint.vertices.push_back(pt);
        }
        if (!detail::read_pod(data, offset, hr.intensity) ||
            !deserialize_env_meta(data, offset, hr.meta)) {
            return false;
        }
        parsed.hazard_regions.push_back(std::move(hr));
    }

    if (ver.minor == kEnvironmentModelContractVersion.minor && offset != data.size()) {
        return false;
    }

    *snap = std::move(parsed);
    return true;
}

} // namespace firevision::building_state
