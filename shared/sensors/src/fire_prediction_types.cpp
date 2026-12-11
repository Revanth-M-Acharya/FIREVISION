#include "firevision/sensors/fire_prediction_types.hpp"

#include <cstring>
#include <iomanip>
#include <sstream>
#include <utility>

namespace firevision::sensors {

namespace {

template <typename T>
void copy_vector_bounded(std::vector<T>& dst, const std::vector<T>& src) {
    dst.clear();
    const std::size_t n = src.size();
    if (n > 0U && n <= dst.max_size()) {
        dst.reserve(n);
        for (std::size_t i = 0U; i < n; ++i) {
            dst.push_back(src[i]);
        }
    }
}

std::uint64_t fnv1a_fp(const std::uint8_t* data, std::size_t len) noexcept {
    constexpr std::uint64_t kOffset = 14695981039346656037ULL;
    constexpr std::uint64_t kPrime = 1099511628211ULL;
    std::uint64_t h = kOffset;
    for (std::size_t i = 0U; i < len; ++i) {
        h ^= data[i];
        h *= kPrime;
    }
    return h;
}

template <typename T>
void put_pod(std::vector<std::uint8_t>& out, const T& val) {
    const auto* p = reinterpret_cast<const std::uint8_t*>(&val);
    out.insert(out.end(), p, p + sizeof(T));
}

template <typename T>
bool get_pod(const std::vector<std::uint8_t>& in, std::size_t& off, T& out) noexcept {
    if (off + sizeof(T) > in.size()) {
        return false;
    }
    std::memcpy(&out, in.data() + off, sizeof(T));
    off += sizeof(T);
    return true;
}

void put_str(std::vector<std::uint8_t>& out, const std::string& s) {
    const std::uint32_t n = static_cast<std::uint32_t>(s.size() <= 1024U ? s.size() : 1024U);
    put_pod(out, n);
    if (n > 0U) {
        const auto* p = reinterpret_cast<const std::uint8_t*>(s.data());
        out.insert(out.end(), p, p + n);
    }
}

bool get_str(const std::vector<std::uint8_t>& in, std::size_t& off, std::string& out) {
    std::uint32_t n = 0U;
    if (!get_pod(in, off, n) || n > 1024U || off + static_cast<std::size_t>(n) > in.size()) {
        return false;
    }
    out.assign(reinterpret_cast<const char*>(in.data() + off), n);
    off += static_cast<std::size_t>(n);
    return true;
}

void put_opt_double(std::vector<std::uint8_t>& out, const std::optional<double>& v) {
    put_pod(out, static_cast<std::uint8_t>(v.has_value() ? 1U : 0U));
    put_pod(out, v.has_value() ? *v : 0.0);
}

bool get_opt_double(const std::vector<std::uint8_t>& in,
                    std::size_t& off,
                    std::optional<double>& out) noexcept {
    std::uint8_t has = 0U;
    double val = 0.0;
    if (!get_pod(in, off, has) || !get_pod(in, off, val)) {
        return false;
    }
    if (has != 0U) {
        out = val;
    } else {
        out.reset();
    }
    return true;
}

} // namespace

MaterialCombustionProfile default_material_profile(FireMaterialClass material_class) noexcept {
    switch (material_class) {
        case FireMaterialClass::NonCombustible:
            return {material_class, 25.0, 20.0, 0.001, 0.01, 0.01, 0.25, 650.0, 950.0};
        case FireMaterialClass::FireRetardant:
            return {material_class, 180.0, 140.0, 0.005, 0.04, 0.04, 0.65, 510.0, 823.15};
        case FireMaterialClass::StandardCommercial:
            return {material_class, 420.0, 320.0, 0.015, 0.08, 0.06, 1.00, 430.0, 773.15};
        case FireMaterialClass::HighFuelLoad:
            return {material_class, 950.0, 620.0, 0.0469, 0.14, 0.10, 1.45, 395.0, 723.15};
        case FireMaterialClass::HazardousFuel:
            return {material_class, 1600.0, 1050.0, 0.120, 0.20, 0.15, 2.00, 365.0, 680.0};
        case FireMaterialClass::Unknown:
            break;
    }
    return {FireMaterialClass::StandardCommercial, 420.0, 320.0, 0.015, 0.08,
            0.06, 1.00, 430.0, 773.15};
}

bool CompartmentFireInput::operator==(const CompartmentFireInput& other) const noexcept {
    return room_id == other.room_id && floor_id == other.floor_id && zone_id == other.zone_id &&
           label == other.label && floor_area_sqm == other.floor_area_sqm &&
           ceiling_height_m == other.ceiling_height_m &&
           material_class == other.material_class && refuge_or_stair == other.refuge_or_stair &&
           ambient_temperature_k == other.ambient_temperature_k &&
           initial_temperature_k == other.initial_temperature_k &&
           initial_smoke_density == other.initial_smoke_density &&
           initial_heat_flux_kw_m2 == other.initial_heat_flux_kw_m2 &&
           initial_co_ppm == other.initial_co_ppm &&
           initial_fire_probability == other.initial_fire_probability &&
           sprinkler_active == other.sprinkler_active && pressurized == other.pressurized;
}

bool OpeningVentilationInput::operator==(const OpeningVentilationInput& other) const noexcept {
    return link_id == other.link_id && from_room_id == other.from_room_id &&
           to_room_id == other.to_room_id && is_door == other.is_door &&
           is_window == other.is_window && is_stair_vertical == other.is_stair_vertical &&
           is_corridor_link == other.is_corridor_link && is_exterior == other.is_exterior &&
           fire_rated == other.fire_rated && width_m == other.width_m &&
           height_m == other.height_m && is_open == other.is_open && breached == other.breached &&
           distance_m == other.distance_m;
}

bool HvacFlowInput::operator==(const HvacFlowInput& other) const noexcept {
    return hvac_id == other.hvac_id && floor_id == other.floor_id && zone_id == other.zone_id &&
           room_id == other.room_id && airflow_m3_per_h == other.airflow_m3_per_h &&
           smoke_damper_closed == other.smoke_damper_closed &&
           pressurized_stairwell == other.pressurized_stairwell;
}

FirePredictionInput::FirePredictionInput(const FirePredictionInput& other)
    : building_id(other.building_id), predicted_at(other.predicted_at) {
    copy_vector_bounded(compartments, other.compartments);
    copy_vector_bounded(openings, other.openings);
    copy_vector_bounded(hvac_units, other.hvac_units);
}

FirePredictionInput& FirePredictionInput::operator=(const FirePredictionInput& other) {
    if (this == &other) {
        return *this;
    }
    FirePredictionInput copy(other);
    *this = std::move(copy);
    return *this;
}

bool FirePredictionInput::operator==(const FirePredictionInput& other) const noexcept {
    return building_id == other.building_id && predicted_at == other.predicted_at &&
           compartments == other.compartments && openings == other.openings &&
           hvac_units == other.hvac_units;
}

bool RoomFirePrediction::operator==(const RoomFirePrediction& other) const noexcept {
    return room_id == other.room_id && floor_id == other.floor_id && zone_id == other.zone_id &&
           label == other.label &&
           predicted_temperature_k == other.predicted_temperature_k &&
           temperature_growth_k == other.temperature_growth_k &&
           predicted_smoke_density == other.predicted_smoke_density &&
           smoke_growth == other.smoke_growth &&
           predicted_heat_flux_kw_m2 == other.predicted_heat_flux_kw_m2 &&
           predicted_co_ppm == other.predicted_co_ppm &&
           predicted_visibility_m == other.predicted_visibility_m &&
           ignition_probability == other.ignition_probability &&
           flashover_risk == other.flashover_risk && arrival_time_s == other.arrival_time_s &&
           affected == other.affected && safe_for_occupancy == other.safe_for_occupancy &&
           zone_kind == other.zone_kind;
}

bool RiskZoneForecast::operator==(const RiskZoneForecast& other) const noexcept {
    return zone_id == other.zone_id && floor_id == other.floor_id && room_id == other.room_id &&
           peak_temperature_k == other.peak_temperature_k &&
           peak_smoke_density == other.peak_smoke_density && risk_score == other.risk_score &&
           earliest_arrival_s == other.earliest_arrival_s && reason == other.reason;
}

bool SafeZoneForecast::operator==(const SafeZoneForecast& other) const noexcept {
    return zone_id == other.zone_id && floor_id == other.floor_id && room_id == other.room_id &&
           max_temperature_k == other.max_temperature_k &&
           max_smoke_density == other.max_smoke_density &&
           min_visibility_m == other.min_visibility_m && safety_margin == other.safety_margin &&
           reason == other.reason;
}

HorizonSpreadPrediction::HorizonSpreadPrediction(const HorizonSpreadPrediction& other)
    : horizon(other.horizon),
      horizon_s(other.horizon_s),
      affected_rooms(other.affected_rooms),
      max_temperature_k(other.max_temperature_k),
      max_smoke_density(other.max_smoke_density),
      max_heat_flux_kw_m2(other.max_heat_flux_kw_m2),
      total_affected_area_sqm(other.total_affected_area_sqm),
      estimated_spread_velocity_m_per_s(other.estimated_spread_velocity_m_per_s),
      summary(other.summary) {
    copy_vector_bounded(affected_room_ids, other.affected_room_ids);
    copy_vector_bounded(room_predictions, other.room_predictions);
    copy_vector_bounded(risk_zones, other.risk_zones);
    copy_vector_bounded(safe_zones, other.safe_zones);
}

HorizonSpreadPrediction& HorizonSpreadPrediction::operator=(const HorizonSpreadPrediction& other) {
    if (this == &other) {
        return *this;
    }
    HorizonSpreadPrediction copy(other);
    *this = std::move(copy);
    return *this;
}

const RoomFirePrediction* HorizonSpreadPrediction::find_room(
    domain::ids::RoomId room_id) const noexcept {
    for (const auto& r : room_predictions) {
        if (r.room_id == room_id) {
            return &r;
        }
    }
    return nullptr;
}

bool HorizonSpreadPrediction::operator==(const HorizonSpreadPrediction& other) const noexcept {
    return horizon == other.horizon && horizon_s == other.horizon_s &&
           affected_rooms == other.affected_rooms &&
           affected_room_ids == other.affected_room_ids &&
           room_predictions == other.room_predictions &&
           max_temperature_k == other.max_temperature_k &&
           max_smoke_density == other.max_smoke_density &&
           max_heat_flux_kw_m2 == other.max_heat_flux_kw_m2 &&
           total_affected_area_sqm == other.total_affected_area_sqm &&
           estimated_spread_velocity_m_per_s == other.estimated_spread_velocity_m_per_s &&
           risk_zones == other.risk_zones && safe_zones == other.safe_zones &&
           summary == other.summary;
}

FirePredictionResult::FirePredictionResult(const FirePredictionResult& other)
    : building_id(other.building_id),
      prediction_sequence(other.prediction_sequence),
      predicted_at(other.predicted_at),
      ambient_temperature_k(other.ambient_temperature_k),
      summary(other.summary) {
    copy_vector_bounded(horizons, other.horizons);
}

FirePredictionResult& FirePredictionResult::operator=(const FirePredictionResult& other) {
    if (this == &other) {
        return *this;
    }
    FirePredictionResult copy(other);
    *this = std::move(copy);
    return *this;
}

const HorizonSpreadPrediction* FirePredictionResult::horizon_prediction(
    PredictionHorizon horizon) const noexcept {
    for (const auto& h : horizons) {
        if (h.horizon == horizon) {
            return &h;
        }
    }
    return nullptr;
}

bool FirePredictionResult::operator==(const FirePredictionResult& other) const noexcept {
    return building_id == other.building_id &&
           prediction_sequence == other.prediction_sequence &&
           predicted_at == other.predicted_at &&
           ambient_temperature_k == other.ambient_temperature_k &&
           horizons == other.horizons && summary == other.summary;
}

std::vector<std::uint8_t> FirePredictionBinaryCodec::serialize_result(
    const FirePredictionResult& r) {
    std::vector<std::uint8_t> out;
    out.reserve(1024U);
    put_pod(out, kFirePredictionMagic);
    put_pod(out, kFirePredictionContractVersion.major);
    put_pod(out, kFirePredictionContractVersion.minor);
    put_pod(out, kFirePredictionContractVersion.patch);

    put_pod(out, r.building_id.value());
    put_pod(out, r.prediction_sequence);
    put_pod(out, r.predicted_at.nanoseconds());
    put_pod(out, static_cast<std::uint8_t>(r.predicted_at.domain()));
    put_pod(out, r.ambient_temperature_k);
    put_str(out, r.summary);

    put_pod(out, static_cast<std::uint32_t>(r.horizons.size()));
    for (const auto& h : r.horizons) {
        put_pod(out, static_cast<std::uint8_t>(h.horizon));
        put_pod(out, h.horizon_s);
        put_pod(out, static_cast<std::uint32_t>(h.affected_rooms));
        put_pod(out, static_cast<std::uint32_t>(h.affected_room_ids.size()));
        for (const auto& rid : h.affected_room_ids) {
            put_pod(out, rid.value());
        }
        put_pod(out, static_cast<std::uint32_t>(h.room_predictions.size()));
        for (const auto& rp : h.room_predictions) {
            put_pod(out, rp.room_id.value());
            put_pod(out, rp.floor_id.value());
            put_pod(out, rp.zone_id.value());
            put_str(out, rp.label);
            put_pod(out, rp.predicted_temperature_k);
            put_pod(out, rp.temperature_growth_k);
            put_pod(out, rp.predicted_smoke_density);
            put_pod(out, rp.smoke_growth);
            put_pod(out, rp.predicted_heat_flux_kw_m2);
            put_pod(out, rp.predicted_co_ppm);
            put_pod(out, rp.predicted_visibility_m);
            put_pod(out, rp.ignition_probability);
            put_pod(out, rp.flashover_risk);
            put_opt_double(out, rp.arrival_time_s);
            put_pod(out, static_cast<std::uint8_t>(rp.affected ? 1U : 0U));
            put_pod(out, static_cast<std::uint8_t>(rp.safe_for_occupancy ? 1U : 0U));
            put_pod(out, static_cast<std::uint8_t>(rp.zone_kind));
        }
        put_pod(out, h.max_temperature_k);
        put_pod(out, h.max_smoke_density);
        put_pod(out, h.max_heat_flux_kw_m2);
        put_pod(out, h.total_affected_area_sqm);
        put_pod(out, h.estimated_spread_velocity_m_per_s);

        put_pod(out, static_cast<std::uint32_t>(h.risk_zones.size()));
        for (const auto& rz : h.risk_zones) {
            put_pod(out, rz.zone_id.value());
            put_pod(out, rz.floor_id.value());
            put_pod(out, rz.room_id.value());
            put_pod(out, rz.peak_temperature_k);
            put_pod(out, rz.peak_smoke_density);
            put_pod(out, rz.risk_score);
            put_opt_double(out, rz.earliest_arrival_s);
            put_str(out, rz.reason);
        }

        put_pod(out, static_cast<std::uint32_t>(h.safe_zones.size()));
        for (const auto& sz : h.safe_zones) {
            put_pod(out, sz.zone_id.value());
            put_pod(out, sz.floor_id.value());
            put_pod(out, sz.room_id.value());
            put_pod(out, sz.max_temperature_k);
            put_pod(out, sz.max_smoke_density);
            put_pod(out, sz.min_visibility_m);
            put_pod(out, sz.safety_margin);
            put_str(out, sz.reason);
        }
        put_str(out, h.summary);
    }

    const std::uint64_t csum = fnv1a_fp(out.data(), out.size());
    put_pod(out, csum);
    return out;
}

core::Result<FirePredictionResult> FirePredictionBinaryCodec::deserialize_result(
    const std::vector<std::uint8_t>& bytes) {
    if (bytes.size() < sizeof(std::uint32_t) + sizeof(std::uint64_t)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Fire prediction frame truncated");
    }
    const std::size_t payload_end = bytes.size() - sizeof(std::uint64_t);
    std::uint64_t stored_csum = 0U;
    std::memcpy(&stored_csum, bytes.data() + payload_end, sizeof(std::uint64_t));
    if (fnv1a_fp(bytes.data(), payload_end) != stored_csum) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Fire prediction checksum mismatch");
    }

    const std::vector<std::uint8_t> body(
        bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(payload_end));
    std::size_t off = 0U;
    std::uint32_t magic = 0U;
    std::uint16_t maj = 0U;
    std::uint16_t min = 0U;
    std::uint16_t pat = 0U;
    if (!get_pod(body, off, magic) || magic != kFirePredictionMagic ||
        !get_pod(body, off, maj) || !get_pod(body, off, min) || !get_pod(body, off, pat) ||
        maj != kFirePredictionContractVersion.major) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid fire prediction magic/version");
    }

    FirePredictionResult r;
    std::uint64_t bld = 0U;
    std::uint64_t ts_ns = 0U;
    std::uint8_t ts_dom = 0U;
    if (!get_pod(body, off, bld) || !get_pod(body, off, r.prediction_sequence) ||
        !get_pod(body, off, ts_ns) || !get_pod(body, off, ts_dom) || ts_dom > 1U ||
        !get_pod(body, off, r.ambient_temperature_k) || !get_str(body, off, r.summary)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Truncated fire prediction header");
    }
    r.building_id = domain::ids::BuildingId(bld);
    r.predicted_at = time::Timestamp(ts_ns, static_cast<time::ClockDomain>(ts_dom));

    std::uint32_t h_cnt = 0U;
    if (!get_pod(body, off, h_cnt) || h_cnt > 16U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid prediction horizon count");
    }
    r.horizons.reserve(h_cnt);
    for (std::uint32_t hi = 0U; hi < h_cnt; ++hi) {
        HorizonSpreadPrediction h;
        std::uint8_t h_enum = 0U;
        std::uint32_t aff_cnt = 0U;
        std::uint32_t aff_id_cnt = 0U;
        if (!get_pod(body, off, h_enum) || !get_pod(body, off, h.horizon_s) ||
            !get_pod(body, off, aff_cnt) || !get_pod(body, off, aff_id_cnt) ||
            aff_id_cnt > 8192U) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Truncated horizon header");
        }
        h.horizon = static_cast<PredictionHorizon>(h_enum);
        h.affected_rooms = aff_cnt;
        h.affected_room_ids.reserve(aff_id_cnt);
        for (std::uint32_t k = 0U; k < aff_id_cnt; ++k) {
            std::uint64_t rid = 0U;
            if (!get_pod(body, off, rid)) {
                return core::Status::failure(core::ErrorCode::InvalidArgument,
                                             "Truncated affected room id");
            }
            h.affected_room_ids.push_back(domain::ids::RoomId(rid));
        }

        std::uint32_t rp_cnt = 0U;
        if (!get_pod(body, off, rp_cnt) || rp_cnt > 8192U) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Invalid room prediction count");
        }
        h.room_predictions.reserve(rp_cnt);
        for (std::uint32_t k = 0U; k < rp_cnt; ++k) {
            RoomFirePrediction rp;
            std::uint64_t rid = 0U;
            std::uint64_t fid = 0U;
            std::uint64_t zid = 0U;
            std::uint8_t aff = 0U;
            std::uint8_t safe = 0U;
            std::uint8_t zkind = 0U;
            if (!get_pod(body, off, rid) || !get_pod(body, off, fid) ||
                !get_pod(body, off, zid) || !get_str(body, off, rp.label) ||
                !get_pod(body, off, rp.predicted_temperature_k) ||
                !get_pod(body, off, rp.temperature_growth_k) ||
                !get_pod(body, off, rp.predicted_smoke_density) ||
                !get_pod(body, off, rp.smoke_growth) ||
                !get_pod(body, off, rp.predicted_heat_flux_kw_m2) ||
                !get_pod(body, off, rp.predicted_co_ppm) ||
                !get_pod(body, off, rp.predicted_visibility_m) ||
                !get_pod(body, off, rp.ignition_probability) ||
                !get_pod(body, off, rp.flashover_risk) ||
                !get_opt_double(body, off, rp.arrival_time_s) ||
                !get_pod(body, off, aff) || !get_pod(body, off, safe) ||
                !get_pod(body, off, zkind)) {
                return core::Status::failure(core::ErrorCode::InvalidArgument,
                                             "Truncated room prediction");
            }
            rp.room_id = domain::ids::RoomId(rid);
            rp.floor_id = domain::ids::FloorId(fid);
            rp.zone_id = domain::ids::ZoneId(zid);
            rp.affected = (aff != 0U);
            rp.safe_for_occupancy = (safe != 0U);
            rp.zone_kind = static_cast<RoomPredictionZoneKind>(zkind);
            h.room_predictions.push_back(std::move(rp));
        }

        std::uint32_t rz_cnt = 0U;
        if (!get_pod(body, off, h.max_temperature_k) ||
            !get_pod(body, off, h.max_smoke_density) ||
            !get_pod(body, off, h.max_heat_flux_kw_m2) ||
            !get_pod(body, off, h.total_affected_area_sqm) ||
            !get_pod(body, off, h.estimated_spread_velocity_m_per_s) ||
            !get_pod(body, off, rz_cnt) || rz_cnt > 8192U) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Truncated horizon aggregates");
        }
        h.risk_zones.reserve(rz_cnt);
        for (std::uint32_t k = 0U; k < rz_cnt; ++k) {
            RiskZoneForecast rz;
            std::uint64_t zid = 0U;
            std::uint64_t fid = 0U;
            std::uint64_t rid = 0U;
            if (!get_pod(body, off, zid) || !get_pod(body, off, fid) ||
                !get_pod(body, off, rid) || !get_pod(body, off, rz.peak_temperature_k) ||
                !get_pod(body, off, rz.peak_smoke_density) || !get_pod(body, off, rz.risk_score) ||
                !get_opt_double(body, off, rz.earliest_arrival_s) ||
                !get_str(body, off, rz.reason)) {
                return core::Status::failure(core::ErrorCode::InvalidArgument,
                                             "Truncated risk zone forecast");
            }
            rz.zone_id = domain::ids::ZoneId(zid);
            rz.floor_id = domain::ids::FloorId(fid);
            rz.room_id = domain::ids::RoomId(rid);
            h.risk_zones.push_back(std::move(rz));
        }

        std::uint32_t sz_cnt = 0U;
        if (!get_pod(body, off, sz_cnt) || sz_cnt > 8192U) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Invalid safe zone count");
        }
        h.safe_zones.reserve(sz_cnt);
        for (std::uint32_t k = 0U; k < sz_cnt; ++k) {
            SafeZoneForecast sz;
            std::uint64_t zid = 0U;
            std::uint64_t fid = 0U;
            std::uint64_t rid = 0U;
            if (!get_pod(body, off, zid) || !get_pod(body, off, fid) ||
                !get_pod(body, off, rid) || !get_pod(body, off, sz.max_temperature_k) ||
                !get_pod(body, off, sz.max_smoke_density) || !get_pod(body, off, sz.min_visibility_m) ||
                !get_pod(body, off, sz.safety_margin) || !get_str(body, off, sz.reason)) {
                return core::Status::failure(core::ErrorCode::InvalidArgument,
                                             "Truncated safe zone forecast");
            }
            sz.zone_id = domain::ids::ZoneId(zid);
            sz.floor_id = domain::ids::FloorId(fid);
            sz.room_id = domain::ids::RoomId(rid);
            h.safe_zones.push_back(std::move(sz));
        }

        if (!get_str(body, off, h.summary)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Truncated horizon summary");
        }
        r.horizons.push_back(std::move(h));
    }

    if (off != body.size()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Trailing bytes in fire prediction frame");
    }
    return r;
}

std::string FirePredictionBinaryCodec::to_json(const FirePredictionResult& r) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(3);
    oss << "{\"building_id\":" << r.building_id.value()
        << ",\"sequence\":" << r.prediction_sequence
        << ",\"predicted_at_ns\":" << r.predicted_at.nanoseconds()
        << ",\"horizons\":[";
    for (std::size_t i = 0U; i < r.horizons.size(); ++i) {
        if (i > 0U) {
            oss << ",";
        }
        const auto& h = r.horizons[i];
        oss << "{\"horizon\":\"" << to_string(h.horizon) << "\""
            << ",\"horizon_s\":" << h.horizon_s
            << ",\"affected_rooms\":" << h.affected_rooms
            << ",\"max_temperature_k\":" << h.max_temperature_k
            << ",\"max_smoke_density\":" << h.max_smoke_density
            << ",\"risk_zones\":" << h.risk_zones.size()
            << ",\"safe_zones\":" << h.safe_zones.size()
            << "}";
    }
    oss << "]}";
    return oss.str();
}

} // namespace firevision::sensors
