#include "firevision/sensors/sensor_fusion_types.hpp"

#include <cstring>
#include <iomanip>
#include <sstream>
#include <tuple>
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

std::uint64_t fnv1a_fusion(const std::uint8_t* data, std::size_t len) noexcept {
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

void put_ts(std::vector<std::uint8_t>& out, const time::Timestamp& ts) {
    put_pod(out, ts.nanoseconds());
    put_pod(out, static_cast<std::uint8_t>(ts.domain()));
}

bool get_ts(const std::vector<std::uint8_t>& in, std::size_t& off, time::Timestamp& ts) noexcept {
    std::uint64_t ns = 0U;
    std::uint8_t dom = 0U;
    if (!get_pod(in, off, ns) || !get_pod(in, off, dom) || dom > 1U) {
        return false;
    }
    ts = time::Timestamp(ns, static_cast<time::ClockDomain>(dom));
    return true;
}

void put_scope(std::vector<std::uint8_t>& out, const FusionScopeKey& s) {
    put_pod(out, s.building_id.value());
    put_pod(out, s.floor_id.value());
    put_pod(out, s.zone_id.value());
    put_pod(out, s.room_id.value());
}

bool get_scope(const std::vector<std::uint8_t>& in, std::size_t& off, FusionScopeKey& s) noexcept {
    std::uint64_t b = 0U;
    std::uint64_t f = 0U;
    std::uint64_t z = 0U;
    std::uint64_t r = 0U;
    if (!get_pod(in, off, b) || !get_pod(in, off, f) || !get_pod(in, off, z) ||
        !get_pod(in, off, r)) {
        return false;
    }
    s.building_id = domain::ids::BuildingId(b);
    s.floor_id = domain::ids::FloorId(f);
    s.zone_id = domain::ids::ZoneId(z);
    s.room_id = domain::ids::RoomId(r);
    return true;
}

} // namespace

bool FusionScopeKey::operator==(const FusionScopeKey& other) const noexcept {
    return building_id == other.building_id && floor_id == other.floor_id &&
           zone_id == other.zone_id && room_id == other.room_id;
}

bool FusionScopeKey::operator<(const FusionScopeKey& other) const noexcept {
    const auto lhs = std::make_tuple(building_id.value(), floor_id.value(),
                                     zone_id.value(), room_id.value());
    const auto rhs = std::make_tuple(other.building_id.value(), other.floor_id.value(),
                                     other.zone_id.value(), other.room_id.value());
    return lhs < rhs;
}

std::string FusionScopeKey::to_string() const {
    return "B" + std::to_string(building_id.value()) + "/F" + std::to_string(floor_id.value()) +
           "/Z" + std::to_string(zone_id.value()) + "/R" + std::to_string(room_id.value());
}

bool SensorEvidenceObservation::operator==(const SensorEvidenceObservation& other) const noexcept {
    return sensor_id == other.sensor_id && sensor_type == other.sensor_type &&
           mapping == other.mapping && location == other.location &&
           payload_kind == other.payload_kind && calibrated_value == other.calibrated_value &&
           binary_state == other.binary_state && integer_count == other.integer_count &&
           target_count == other.target_count &&
           normalized_activation == other.normalized_activation &&
           sensor_confidence == other.sensor_confidence && health == other.health &&
           quality == other.quality && status == other.status &&
           calibration_valid == other.calibration_valid && simulated == other.simulated &&
           sequence == other.sequence && event_time == other.event_time &&
           receive_time == other.receive_time;
}

bool FusedSourceAttribution::operator==(const FusedSourceAttribution& other) const noexcept {
    return sensor_id == other.sensor_id && sensor_type == other.sensor_type &&
           weight == other.weight && evidence_probability == other.evidence_probability &&
           reliability == other.reliability && disagreement_score == other.disagreement_score &&
           is_stale == other.is_stale && is_outlier == other.is_outlier &&
           health == other.health && quality == other.quality &&
           last_sample_at == other.last_sample_at && note == other.note;
}

ConflictDiagnostics::ConflictDiagnostics(const ConflictDiagnostics& other)
    : has_conflict(other.has_conflict),
      conflict_score(other.conflict_score),
      shannon_entropy(other.shannon_entropy),
      strategy_used(other.strategy_used),
      summary(other.summary) {
    copy_vector_bounded(disagreeing_sensor_ids, other.disagreeing_sensor_ids);
    copy_vector_bounded(outlier_sensor_ids, other.outlier_sensor_ids);
}

ConflictDiagnostics& ConflictDiagnostics::operator=(const ConflictDiagnostics& other) {
    if (this == &other) {
        return *this;
    }
    ConflictDiagnostics copy(other);
    *this = std::move(copy);
    return *this;
}

bool ConflictDiagnostics::operator==(const ConflictDiagnostics& other) const noexcept {
    return has_conflict == other.has_conflict && conflict_score == other.conflict_score &&
           shannon_entropy == other.shannon_entropy &&
           disagreeing_sensor_ids == other.disagreeing_sensor_ids &&
           outlier_sensor_ids == other.outlier_sensor_ids &&
           strategy_used == other.strategy_used && summary == other.summary;
}

bool FalseAlarmAssessment::operator==(const FalseAlarmAssessment& other) const noexcept {
    return likely_false_alarm == other.likely_false_alarm &&
           false_alarm_probability == other.false_alarm_probability && reason == other.reason &&
           corroborating_modalities == other.corroborating_modalities && summary == other.summary;
}

MissingDataDiagnostics::MissingDataDiagnostics(const MissingDataDiagnostics& other)
    : stale_sensor_count(other.stale_sensor_count),
      faulted_sensor_count(other.faulted_sensor_count),
      missing_ratio(other.missing_ratio),
      degraded_mode(other.degraded_mode) {
    copy_vector_bounded(expected_modalities, other.expected_modalities);
    copy_vector_bounded(observed_modalities, other.observed_modalities);
    copy_vector_bounded(missing_modalities, other.missing_modalities);
}

MissingDataDiagnostics& MissingDataDiagnostics::operator=(const MissingDataDiagnostics& other) {
    if (this == &other) {
        return *this;
    }
    MissingDataDiagnostics copy(other);
    *this = std::move(copy);
    return *this;
}

bool MissingDataDiagnostics::operator==(const MissingDataDiagnostics& other) const noexcept {
    return expected_modalities == other.expected_modalities &&
           observed_modalities == other.observed_modalities &&
           missing_modalities == other.missing_modalities &&
           stale_sensor_count == other.stale_sensor_count &&
           faulted_sensor_count == other.faulted_sensor_count &&
           missing_ratio == other.missing_ratio && degraded_mode == other.degraded_mode;
}

bool UncertaintyEstimate::operator==(const UncertaintyEstimate& other) const noexcept {
    return epistemic_uncertainty == other.epistemic_uncertainty &&
           aleatoric_uncertainty == other.aleatoric_uncertainty &&
           total_uncertainty == other.total_uncertainty &&
           credible_interval_low == other.credible_interval_low &&
           credible_interval_high == other.credible_interval_high;
}

FusedAssessment::FusedAssessment(const FusedAssessment& other)
    : assessment_id(other.assessment_id),
      hypothesis(other.hypothesis),
      scope(other.scope),
      probability(other.probability),
      confidence(other.confidence),
      reliability(other.reliability),
      quality(other.quality),
      active(other.active),
      recommended_priority(other.recommended_priority),
      fused_at(other.fused_at),
      conflict(other.conflict),
      false_alarm(other.false_alarm),
      missing_data(other.missing_data),
      uncertainty(other.uncertainty),
      summary(other.summary) {
    copy_vector_bounded(source_attributions, other.source_attributions);
}

FusedAssessment& FusedAssessment::operator=(const FusedAssessment& other) {
    if (this == &other) {
        return *this;
    }
    FusedAssessment copy(other);
    *this = std::move(copy);
    return *this;
}

bool FusedAssessment::operator==(const FusedAssessment& other) const noexcept {
    return assessment_id == other.assessment_id && hypothesis == other.hypothesis &&
           scope == other.scope && probability == other.probability &&
           confidence == other.confidence && reliability == other.reliability &&
           quality == other.quality && active == other.active &&
           recommended_priority == other.recommended_priority && fused_at == other.fused_at &&
           source_attributions == other.source_attributions && conflict == other.conflict &&
           false_alarm == other.false_alarm && missing_data == other.missing_data &&
           uncertainty == other.uncertainty && summary == other.summary;
}

FusionZoneSummary::FusionZoneSummary(const FusionZoneSummary& other)
    : scope(other.scope),
      assessment_sequence(other.assessment_sequence),
      assessed_at(other.assessed_at),
      fire_probability(other.fire_probability),
      fire_confidence(other.fire_confidence),
      smoke_probability(other.smoke_probability),
      evacuation_need_probability(other.evacuation_need_probability),
      evacuation_confidence(other.evacuation_confidence),
      occupancy_probability(other.occupancy_probability),
      structural_risk_probability(other.structural_risk_probability),
      estimated_temperature_kelvin(other.estimated_temperature_kelvin),
      estimated_smoke_density(other.estimated_smoke_density),
      estimated_co_ppm(other.estimated_co_ppm),
      estimated_occupants(other.estimated_occupants),
      overall_reliability(other.overall_reliability),
      overall_uncertainty(other.overall_uncertainty),
      any_conflict(other.any_conflict),
      any_false_alarm_suppressed(other.any_false_alarm_suppressed),
      degraded_mode(other.degraded_mode),
      any_simulated(other.any_simulated),
      summary(other.summary) {
    copy_vector_bounded(assessments, other.assessments);
}

FusionZoneSummary& FusionZoneSummary::operator=(const FusionZoneSummary& other) {
    if (this == &other) {
        return *this;
    }
    FusionZoneSummary copy(other);
    *this = std::move(copy);
    return *this;
}

const FusedAssessment* FusionZoneSummary::find_hypothesis(
    FusionHypothesisKind kind) const noexcept {
    for (const auto& a : assessments) {
        if (a.hypothesis == kind) {
            return &a;
        }
    }
    return nullptr;
}

bool FusionZoneSummary::operator==(const FusionZoneSummary& other) const noexcept {
    return scope == other.scope && assessment_sequence == other.assessment_sequence &&
           assessed_at == other.assessed_at && fire_probability == other.fire_probability &&
           fire_confidence == other.fire_confidence &&
           smoke_probability == other.smoke_probability &&
           evacuation_need_probability == other.evacuation_need_probability &&
           evacuation_confidence == other.evacuation_confidence &&
           occupancy_probability == other.occupancy_probability &&
           structural_risk_probability == other.structural_risk_probability &&
           estimated_temperature_kelvin == other.estimated_temperature_kelvin &&
           estimated_smoke_density == other.estimated_smoke_density &&
           estimated_co_ppm == other.estimated_co_ppm &&
           estimated_occupants == other.estimated_occupants &&
           overall_reliability == other.overall_reliability &&
           overall_uncertainty == other.overall_uncertainty &&
           any_conflict == other.any_conflict &&
           any_false_alarm_suppressed == other.any_false_alarm_suppressed &&
           degraded_mode == other.degraded_mode && any_simulated == other.any_simulated &&
           assessments == other.assessments && summary == other.summary;
}

std::vector<std::uint8_t> FusionBinaryCodec::serialize_summary(const FusionZoneSummary& s) {
    std::vector<std::uint8_t> out;
    out.reserve(512U);
    put_pod(out, kFusionContractMagic);
    put_pod(out, kFusionContractVersion.major);
    put_pod(out, kFusionContractVersion.minor);
    put_pod(out, kFusionContractVersion.patch);

    put_scope(out, s.scope);
    put_pod(out, s.assessment_sequence);
    put_ts(out, s.assessed_at);
    put_pod(out, s.fire_probability);
    put_pod(out, s.fire_confidence);
    put_pod(out, s.smoke_probability);
    put_pod(out, s.evacuation_need_probability);
    put_pod(out, s.evacuation_confidence);
    put_pod(out, s.occupancy_probability);
    put_pod(out, s.structural_risk_probability);
    put_pod(out, s.estimated_temperature_kelvin);
    put_pod(out, s.estimated_smoke_density);
    put_pod(out, s.estimated_co_ppm);
    put_pod(out, s.estimated_occupants);
    put_pod(out, s.overall_reliability);
    put_pod(out, s.overall_uncertainty.epistemic_uncertainty);
    put_pod(out, s.overall_uncertainty.aleatoric_uncertainty);
    put_pod(out, s.overall_uncertainty.total_uncertainty);
    put_pod(out, s.overall_uncertainty.credible_interval_low);
    put_pod(out, s.overall_uncertainty.credible_interval_high);
    put_pod(out, static_cast<std::uint8_t>(s.any_conflict ? 1U : 0U));
    put_pod(out, static_cast<std::uint8_t>(s.any_false_alarm_suppressed ? 1U : 0U));
    put_pod(out, static_cast<std::uint8_t>(s.degraded_mode ? 1U : 0U));
    put_pod(out, static_cast<std::uint8_t>(s.any_simulated ? 1U : 0U));
    put_str(out, s.summary);

    const std::uint32_t count = static_cast<std::uint32_t>(s.assessments.size());
    put_pod(out, count);
    for (const auto& a : s.assessments) {
        put_pod(out, a.assessment_id);
        put_pod(out, static_cast<std::uint8_t>(a.hypothesis));
        put_scope(out, a.scope);
        put_pod(out, a.probability);
        put_pod(out, a.confidence);
        put_pod(out, a.reliability);
        put_pod(out, static_cast<std::uint8_t>(a.quality));
        put_pod(out, static_cast<std::uint8_t>(a.active ? 1U : 0U));
        put_pod(out, static_cast<std::uint8_t>(a.recommended_priority));
        put_ts(out, a.fused_at);

        put_pod(out, static_cast<std::uint32_t>(a.source_attributions.size()));
        for (const auto& sa : a.source_attributions) {
            put_pod(out, sa.sensor_id.value());
            put_pod(out, static_cast<std::uint16_t>(sa.sensor_type));
            put_pod(out, sa.weight);
            put_pod(out, sa.evidence_probability);
            put_pod(out, sa.reliability);
            put_pod(out, sa.disagreement_score);
            put_pod(out, static_cast<std::uint8_t>(sa.is_stale ? 1U : 0U));
            put_pod(out, static_cast<std::uint8_t>(sa.is_outlier ? 1U : 0U));
            put_pod(out, static_cast<std::uint8_t>(sa.health));
            put_pod(out, static_cast<std::uint8_t>(sa.quality));
            put_ts(out, sa.last_sample_at);
            put_str(out, sa.note);
        }

        put_pod(out, static_cast<std::uint8_t>(a.conflict.has_conflict ? 1U : 0U));
        put_pod(out, a.conflict.conflict_score);
        put_pod(out, a.conflict.shannon_entropy);
        put_pod(out, static_cast<std::uint8_t>(a.conflict.strategy_used));
        put_pod(out, static_cast<std::uint32_t>(a.conflict.disagreeing_sensor_ids.size()));
        for (const auto& id : a.conflict.disagreeing_sensor_ids) {
            put_pod(out, id.value());
        }
        put_pod(out, static_cast<std::uint32_t>(a.conflict.outlier_sensor_ids.size()));
        for (const auto& id : a.conflict.outlier_sensor_ids) {
            put_pod(out, id.value());
        }
        put_str(out, a.conflict.summary);

        put_pod(out, static_cast<std::uint8_t>(a.false_alarm.likely_false_alarm ? 1U : 0U));
        put_pod(out, a.false_alarm.false_alarm_probability);
        put_pod(out, static_cast<std::uint8_t>(a.false_alarm.reason));
        put_pod(out, static_cast<std::uint32_t>(a.false_alarm.corroborating_modalities));
        put_str(out, a.false_alarm.summary);

        put_pod(out, static_cast<std::uint32_t>(a.missing_data.expected_modalities.size()));
        for (const auto t : a.missing_data.expected_modalities) {
            put_pod(out, static_cast<std::uint16_t>(t));
        }
        put_pod(out, static_cast<std::uint32_t>(a.missing_data.observed_modalities.size()));
        for (const auto t : a.missing_data.observed_modalities) {
            put_pod(out, static_cast<std::uint16_t>(t));
        }
        put_pod(out, static_cast<std::uint32_t>(a.missing_data.missing_modalities.size()));
        for (const auto t : a.missing_data.missing_modalities) {
            put_pod(out, static_cast<std::uint16_t>(t));
        }
        put_pod(out, static_cast<std::uint32_t>(a.missing_data.stale_sensor_count));
        put_pod(out, static_cast<std::uint32_t>(a.missing_data.faulted_sensor_count));
        put_pod(out, a.missing_data.missing_ratio);
        put_pod(out, static_cast<std::uint8_t>(a.missing_data.degraded_mode ? 1U : 0U));

        put_pod(out, a.uncertainty.epistemic_uncertainty);
        put_pod(out, a.uncertainty.aleatoric_uncertainty);
        put_pod(out, a.uncertainty.total_uncertainty);
        put_pod(out, a.uncertainty.credible_interval_low);
        put_pod(out, a.uncertainty.credible_interval_high);
        put_str(out, a.summary);
    }

    const std::uint64_t csum = fnv1a_fusion(out.data(), out.size());
    put_pod(out, csum);
    return out;
}

core::Result<FusionZoneSummary> FusionBinaryCodec::deserialize_summary(
    const std::vector<std::uint8_t>& bytes) {
    if (bytes.size() < sizeof(std::uint32_t) + sizeof(std::uint64_t)) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument, "Fusion summary frame truncated");
    }
    const std::size_t payload_end = bytes.size() - sizeof(std::uint64_t);
    std::uint64_t stored_csum = 0U;
    std::memcpy(&stored_csum, bytes.data() + payload_end, sizeof(std::uint64_t));
    if (fnv1a_fusion(bytes.data(), payload_end) != stored_csum) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument, "Fusion summary checksum mismatch");
    }

    const std::vector<std::uint8_t> body(bytes.begin(),
                                         bytes.begin() + static_cast<std::ptrdiff_t>(payload_end));
    std::size_t off = 0U;
    std::uint32_t magic = 0U;
    std::uint16_t maj = 0U;
    std::uint16_t min = 0U;
    std::uint16_t pat = 0U;
    if (!get_pod(body, off, magic) || magic != kFusionContractMagic ||
        !get_pod(body, off, maj) || !get_pod(body, off, min) || !get_pod(body, off, pat) ||
        maj != kFusionContractVersion.major) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument, "Invalid fusion summary magic/version");
    }

    FusionZoneSummary s;
    std::uint8_t b1 = 0U;
    std::uint8_t b2 = 0U;
    std::uint8_t b3 = 0U;
    std::uint8_t b4 = 0U;
    if (!get_scope(body, off, s.scope) ||
        !get_pod(body, off, s.assessment_sequence) ||
        !get_ts(body, off, s.assessed_at) ||
        !get_pod(body, off, s.fire_probability) ||
        !get_pod(body, off, s.fire_confidence) ||
        !get_pod(body, off, s.smoke_probability) ||
        !get_pod(body, off, s.evacuation_need_probability) ||
        !get_pod(body, off, s.evacuation_confidence) ||
        !get_pod(body, off, s.occupancy_probability) ||
        !get_pod(body, off, s.structural_risk_probability) ||
        !get_pod(body, off, s.estimated_temperature_kelvin) ||
        !get_pod(body, off, s.estimated_smoke_density) ||
        !get_pod(body, off, s.estimated_co_ppm) ||
        !get_pod(body, off, s.estimated_occupants) ||
        !get_pod(body, off, s.overall_reliability) ||
        !get_pod(body, off, s.overall_uncertainty.epistemic_uncertainty) ||
        !get_pod(body, off, s.overall_uncertainty.aleatoric_uncertainty) ||
        !get_pod(body, off, s.overall_uncertainty.total_uncertainty) ||
        !get_pod(body, off, s.overall_uncertainty.credible_interval_low) ||
        !get_pod(body, off, s.overall_uncertainty.credible_interval_high) ||
        !get_pod(body, off, b1) || !get_pod(body, off, b2) ||
        !get_pod(body, off, b3) || !get_pod(body, off, b4) ||
        !get_str(body, off, s.summary)) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument, "Truncated fusion summary header");
    }
    s.any_conflict = (b1 != 0U);
    s.any_false_alarm_suppressed = (b2 != 0U);
    s.degraded_mode = (b3 != 0U);
    s.any_simulated = (b4 != 0U);

    std::uint32_t count = 0U;
    if (!get_pod(body, off, count) || count > 32U) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument, "Invalid fusion assessment count");
    }
    s.assessments.reserve(count);
    for (std::uint32_t i = 0U; i < count; ++i) {
        FusedAssessment a;
        std::uint8_t hyp = 0U;
        std::uint8_t qual = 0U;
        std::uint8_t act = 0U;
        std::uint8_t prio = 0U;
        if (!get_pod(body, off, a.assessment_id) || !get_pod(body, off, hyp) ||
            !get_scope(body, off, a.scope) || !get_pod(body, off, a.probability) ||
            !get_pod(body, off, a.confidence) || !get_pod(body, off, a.reliability) ||
            !get_pod(body, off, qual) || !get_pod(body, off, act) ||
            !get_pod(body, off, prio) || !get_ts(body, off, a.fused_at)) {
            return core::Status::failure(
                core::ErrorCode::InvalidArgument, "Truncated fused assessment");
        }
        a.hypothesis = static_cast<FusionHypothesisKind>(hyp);
        a.quality = static_cast<FusionQualityLevel>(qual);
        a.active = (act != 0U);
        a.recommended_priority = static_cast<events::EventPriority>(prio);

        std::uint32_t sa_n = 0U;
        if (!get_pod(body, off, sa_n) || sa_n > 1024U) {
            return core::Status::failure(
                core::ErrorCode::InvalidArgument, "Invalid attribution count");
        }
        a.source_attributions.reserve(sa_n);
        for (std::uint32_t j = 0U; j < sa_n; ++j) {
            FusedSourceAttribution sa;
            std::uint64_t sid = 0U;
            std::uint16_t stype = 0U;
            std::uint8_t st = 0U;
            std::uint8_t ol = 0U;
            std::uint8_t h = 0U;
            std::uint8_t q = 0U;
            if (!get_pod(body, off, sid) || !get_pod(body, off, stype) ||
                !get_pod(body, off, sa.weight) ||
                !get_pod(body, off, sa.evidence_probability) ||
                !get_pod(body, off, sa.reliability) ||
                !get_pod(body, off, sa.disagreement_score) ||
                !get_pod(body, off, st) || !get_pod(body, off, ol) ||
                !get_pod(body, off, h) || !get_pod(body, off, q) ||
                !get_ts(body, off, sa.last_sample_at) || !get_str(body, off, sa.note)) {
                return core::Status::failure(
                    core::ErrorCode::InvalidArgument, "Truncated attribution record");
            }
            sa.sensor_id = domain::ids::SensorId(sid);
            sa.sensor_type = static_cast<UniversalSensorType>(stype);
            sa.is_stale = (st != 0U);
            sa.is_outlier = (ol != 0U);
            sa.health = static_cast<SensorHealth>(h);
            sa.quality = static_cast<SensorDataQuality>(q);
            a.source_attributions.push_back(std::move(sa));
        }

        std::uint8_t hc = 0U;
        std::uint8_t strat = 0U;
        std::uint32_t dn = 0U;
        std::uint32_t on = 0U;
        if (!get_pod(body, off, hc) || !get_pod(body, off, a.conflict.conflict_score) ||
            !get_pod(body, off, a.conflict.shannon_entropy) || !get_pod(body, off, strat) ||
            !get_pod(body, off, dn) || dn > 1024U) {
            return core::Status::failure(
                core::ErrorCode::InvalidArgument, "Truncated conflict section");
        }
        a.conflict.has_conflict = (hc != 0U);
        a.conflict.strategy_used = static_cast<ConflictResolutionStrategy>(strat);
        for (std::uint32_t k = 0U; k < dn; ++k) {
            std::uint64_t id = 0U;
            if (!get_pod(body, off, id)) {
                return core::Status::failure(
                    core::ErrorCode::InvalidArgument, "Truncated disagreeing id");
            }
            a.conflict.disagreeing_sensor_ids.push_back(domain::ids::SensorId(id));
        }
        if (!get_pod(body, off, on) || on > 1024U) {
            return core::Status::failure(
                core::ErrorCode::InvalidArgument, "Invalid outlier count");
        }
        for (std::uint32_t k = 0U; k < on; ++k) {
            std::uint64_t id = 0U;
            if (!get_pod(body, off, id)) {
                return core::Status::failure(
                    core::ErrorCode::InvalidArgument, "Truncated outlier id");
            }
            a.conflict.outlier_sensor_ids.push_back(domain::ids::SensorId(id));
        }
        if (!get_str(body, off, a.conflict.summary)) {
            return core::Status::failure(
                core::ErrorCode::InvalidArgument, "Truncated conflict summary");
        }

        std::uint8_t lfa = 0U;
        std::uint8_t far = 0U;
        std::uint32_t corr = 0U;
        if (!get_pod(body, off, lfa) || !get_pod(body, off, a.false_alarm.false_alarm_probability) ||
            !get_pod(body, off, far) || !get_pod(body, off, corr) ||
            !get_str(body, off, a.false_alarm.summary)) {
            return core::Status::failure(
                core::ErrorCode::InvalidArgument, "Truncated false alarm section");
        }
        a.false_alarm.likely_false_alarm = (lfa != 0U);
        a.false_alarm.reason = static_cast<FalseAlarmReason>(far);
        a.false_alarm.corroborating_modalities = corr;

        auto read_mod_list = [&](std::vector<UniversalSensorType>& target) -> bool {
            std::uint32_t n = 0U;
            if (!get_pod(body, off, n) || n > 64U) {
                return false;
            }
            target.reserve(n);
            for (std::uint32_t k = 0U; k < n; ++k) {
                std::uint16_t t = 0U;
                if (!get_pod(body, off, t)) {
                    return false;
                }
                target.push_back(static_cast<UniversalSensorType>(t));
            }
            return true;
        };
        std::uint32_t st_cnt = 0U;
        std::uint32_t fl_cnt = 0U;
        std::uint8_t deg = 0U;
        if (!read_mod_list(a.missing_data.expected_modalities) ||
            !read_mod_list(a.missing_data.observed_modalities) ||
            !read_mod_list(a.missing_data.missing_modalities) ||
            !get_pod(body, off, st_cnt) || !get_pod(body, off, fl_cnt) ||
            !get_pod(body, off, a.missing_data.missing_ratio) || !get_pod(body, off, deg)) {
            return core::Status::failure(
                core::ErrorCode::InvalidArgument, "Truncated missing data section");
        }
        a.missing_data.stale_sensor_count = st_cnt;
        a.missing_data.faulted_sensor_count = fl_cnt;
        a.missing_data.degraded_mode = (deg != 0U);

        if (!get_pod(body, off, a.uncertainty.epistemic_uncertainty) ||
            !get_pod(body, off, a.uncertainty.aleatoric_uncertainty) ||
            !get_pod(body, off, a.uncertainty.total_uncertainty) ||
            !get_pod(body, off, a.uncertainty.credible_interval_low) ||
            !get_pod(body, off, a.uncertainty.credible_interval_high) ||
            !get_str(body, off, a.summary)) {
            return core::Status::failure(
                core::ErrorCode::InvalidArgument, "Truncated uncertainty/summary section");
        }

        s.assessments.push_back(std::move(a));
    }

    if (off != body.size()) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument, "Trailing bytes in fusion summary frame");
    }
    return s;
}

std::string FusionBinaryCodec::to_json(const FusionZoneSummary& s) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(4);
    oss << "{"
        << "\"scope\":\"" << s.scope.to_string() << "\","
        << "\"sequence\":" << s.assessment_sequence << ","
        << "\"assessed_at_ns\":" << s.assessed_at.nanoseconds() << ","
        << "\"fire_probability\":" << s.fire_probability << ","
        << "\"fire_confidence\":" << s.fire_confidence << ","
        << "\"smoke_probability\":" << s.smoke_probability << ","
        << "\"evacuation_need_probability\":" << s.evacuation_need_probability << ","
        << "\"evacuation_confidence\":" << s.evacuation_confidence << ","
        << "\"occupancy_probability\":" << s.occupancy_probability << ","
        << "\"structural_risk_probability\":" << s.structural_risk_probability << ","
        << "\"estimated_temperature_k\":" << s.estimated_temperature_kelvin << ","
        << "\"estimated_smoke_density\":" << s.estimated_smoke_density << ","
        << "\"estimated_co_ppm\":" << s.estimated_co_ppm << ","
        << "\"estimated_occupants\":" << s.estimated_occupants << ","
        << "\"overall_reliability\":" << s.overall_reliability << ","
        << "\"epistemic_uncertainty\":" << s.overall_uncertainty.epistemic_uncertainty << ","
        << "\"aleatoric_uncertainty\":" << s.overall_uncertainty.aleatoric_uncertainty << ","
        << "\"any_conflict\":" << (s.any_conflict ? "true" : "false") << ","
        << "\"any_false_alarm_suppressed\":" << (s.any_false_alarm_suppressed ? "true" : "false")
        << ","
        << "\"degraded_mode\":" << (s.degraded_mode ? "true" : "false") << ","
        << "\"hypotheses\":[";
    for (std::size_t i = 0U; i < s.assessments.size(); ++i) {
        if (i > 0U) {
            oss << ",";
        }
        const auto& a = s.assessments[i];
        oss << "{\"kind\":\"" << to_string(a.hypothesis) << "\","
            << "\"probability\":" << a.probability << ","
            << "\"confidence\":" << a.confidence << ","
            << "\"reliability\":" << a.reliability << ","
            << "\"quality\":\"" << to_string(a.quality) << "\","
            << "\"active\":" << (a.active ? "true" : "false") << ","
            << "\"false_alarm\":" << (a.false_alarm.likely_false_alarm ? "true" : "false") << ","
            << "\"conflict\":" << (a.conflict.has_conflict ? "true" : "false") << ","
            << "\"missing_ratio\":" << a.missing_data.missing_ratio << ","
            << "\"ci\":[" << a.uncertainty.credible_interval_low << ","
            << a.uncertainty.credible_interval_high << "]"
            << "}";
    }
    oss << "]}";
    return oss.str();
}

} // namespace firevision::sensors
