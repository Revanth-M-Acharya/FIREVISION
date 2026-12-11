#include "firevision/sensors/ai_risk_types.hpp"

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

std::uint64_t fnv1a_ai(const std::uint8_t* data, std::size_t len) noexcept {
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

void put_req(std::vector<std::uint8_t>& out, const ResourceRequirement& req) {
    put_pod(out, static_cast<std::uint8_t>(req.kind));
    put_pod(out, req.units_needed);
    put_pod(out, req.target_floor_id.value());
    put_pod(out, req.target_zone_id.value());
    put_pod(out, req.target_room_id.value());
    put_pod(out, static_cast<std::uint8_t>(req.priority));
    put_str(out, req.rationale);
}

bool get_req(const std::vector<std::uint8_t>& in,
             std::size_t& off,
             ResourceRequirement& req) {
    std::uint8_t k = 0U;
    std::uint64_t f = 0U;
    std::uint64_t z = 0U;
    std::uint64_t r = 0U;
    std::uint8_t p = 0U;
    if (!get_pod(in, off, k) || !get_pod(in, off, req.units_needed) || !get_pod(in, off, f) ||
        !get_pod(in, off, z) || !get_pod(in, off, r) || !get_pod(in, off, p) ||
        !get_str(in, off, req.rationale)) {
        return false;
    }
    req.kind = static_cast<EmergencyResourceKind>(k);
    req.target_floor_id = domain::ids::FloorId(f);
    req.target_zone_id = domain::ids::ZoneId(z);
    req.target_room_id = domain::ids::RoomId(r);
    req.priority = static_cast<TacticalPriorityTier>(p);
    return true;
}

} // namespace

bool ResourceRequirement::operator==(const ResourceRequirement& other) const noexcept {
    return kind == other.kind && units_needed == other.units_needed &&
           target_floor_id == other.target_floor_id && target_zone_id == other.target_zone_id &&
           target_room_id == other.target_room_id && priority == other.priority &&
           rationale == other.rationale;
}

bool ResourceAllocationItem::operator==(const ResourceAllocationItem& other) const noexcept {
    return allocation_id == other.allocation_id && resource_kind == other.resource_kind &&
           assigned_unit_label == other.assigned_unit_label &&
           target_floor_id == other.target_floor_id && target_zone_id == other.target_zone_id &&
           target_room_id == other.target_room_id && units_allocated == other.units_allocated &&
           priority == other.priority && mission_summary == other.mission_summary;
}

bool AvailableResourcePool::operator==(const AvailableResourcePool& other) const noexcept {
    return fire_engine_crews == other.fire_engine_crews &&
           ladder_teams == other.ladder_teams && rescue_squads == other.rescue_squads &&
           medical_emt_units == other.medical_emt_units && hazmat_units == other.hazmat_units &&
           command_post_units == other.command_post_units &&
           utility_techs == other.utility_techs && drone_units == other.drone_units;
}

bool MedicalRiskAssessment::operator==(const MedicalRiskAssessment& other) const noexcept {
    return overall_medical_risk == other.overall_medical_risk &&
           thermal_burn_risk == other.thermal_burn_risk &&
           smoke_inhalation_risk == other.smoke_inhalation_risk &&
           co_poisoning_risk == other.co_poisoning_risk &&
           crush_trauma_risk == other.crush_trauma_risk &&
           estimated_people_at_risk == other.estimated_people_at_risk &&
           vulnerable_people_at_risk == other.vulnerable_people_at_risk &&
           triage_level == other.triage_level && clinical_summary == other.clinical_summary;
}

bool CommandSuggestion::operator==(const CommandSuggestion& other) const noexcept {
    return suggestion_id == other.suggestion_id && target_role == other.target_role &&
           action == other.action && priority == other.priority &&
           confidence == other.confidence && floor_id == other.floor_id &&
           zone_id == other.zone_id && room_id == other.room_id &&
           urgency_window_s == other.urgency_window_s && command_text == other.command_text &&
           reasoning == other.reasoning;
}

RoomRiskAssessment::RoomRiskAssessment(const RoomRiskAssessment& other)
    : building_id(other.building_id),
      floor_id(other.floor_id),
      zone_id(other.zone_id),
      room_id(other.room_id),
      label(other.label),
      severity(other.severity),
      priority(other.priority),
      threat_level(other.threat_level),
      risk_score(other.risk_score),
      escalation_factor(other.escalation_factor),
      confidence(other.confidence),
      medical_risk(other.medical_risk),
      recommended_action(other.recommended_action),
      rationale(other.rationale) {
    copy_vector_bounded(required_resources, other.required_resources);
}

RoomRiskAssessment& RoomRiskAssessment::operator=(const RoomRiskAssessment& other) {
    if (this == &other) {
        return *this;
    }
    RoomRiskAssessment copy(other);
    *this = std::move(copy);
    return *this;
}

bool RoomRiskAssessment::operator==(const RoomRiskAssessment& other) const noexcept {
    return building_id == other.building_id && floor_id == other.floor_id &&
           zone_id == other.zone_id && room_id == other.room_id && label == other.label &&
           severity == other.severity && priority == other.priority &&
           threat_level == other.threat_level && risk_score == other.risk_score &&
           escalation_factor == other.escalation_factor && confidence == other.confidence &&
           medical_risk == other.medical_risk &&
           recommended_action == other.recommended_action &&
           required_resources == other.required_resources && rationale == other.rationale;
}

BuildingRiskAssessment::BuildingRiskAssessment(const BuildingRiskAssessment& other)
    : building_id(other.building_id),
      assessed_at(other.assessed_at),
      assessment_sequence(other.assessment_sequence),
      severity(other.severity),
      priority(other.priority),
      threat_level(other.threat_level),
      overall_risk_score(other.overall_risk_score),
      overall_medical_risk(other.overall_medical_risk),
      confidence(other.confidence),
      total_people_at_risk(other.total_people_at_risk),
      vulnerable_people_at_risk(other.vulnerable_people_at_risk),
      primary_action(other.primary_action),
      medical_summary(other.medical_summary),
      summary(other.summary) {
    copy_vector_bounded(room_risks, other.room_risks);
    copy_vector_bounded(required_resources, other.required_resources);
    copy_vector_bounded(resource_allocations, other.resource_allocations);
    copy_vector_bounded(unmet_resource_shortfalls, other.unmet_resource_shortfalls);
    copy_vector_bounded(command_suggestions, other.command_suggestions);
}

BuildingRiskAssessment& BuildingRiskAssessment::operator=(const BuildingRiskAssessment& other) {
    if (this == &other) {
        return *this;
    }
    BuildingRiskAssessment copy(other);
    *this = std::move(copy);
    return *this;
}

const RoomRiskAssessment* BuildingRiskAssessment::find_room(
    domain::ids::RoomId room_id) const noexcept {
    for (const auto& r : room_risks) {
        if (r.room_id == room_id) {
            return &r;
        }
    }
    return nullptr;
}

bool BuildingRiskAssessment::operator==(const BuildingRiskAssessment& other) const noexcept {
    return building_id == other.building_id && assessed_at == other.assessed_at &&
           assessment_sequence == other.assessment_sequence && severity == other.severity &&
           priority == other.priority && threat_level == other.threat_level &&
           overall_risk_score == other.overall_risk_score &&
           overall_medical_risk == other.overall_medical_risk &&
           confidence == other.confidence &&
           total_people_at_risk == other.total_people_at_risk &&
           vulnerable_people_at_risk == other.vulnerable_people_at_risk &&
           primary_action == other.primary_action && room_risks == other.room_risks &&
           required_resources == other.required_resources &&
           resource_allocations == other.resource_allocations &&
           unmet_resource_shortfalls == other.unmet_resource_shortfalls &&
           command_suggestions == other.command_suggestions &&
           medical_summary == other.medical_summary && summary == other.summary;
}

std::vector<std::uint8_t> AiRiskBinaryCodec::serialize_assessment(
    const BuildingRiskAssessment& a) {
    std::vector<std::uint8_t> out;
    out.reserve(512U);
    put_pod(out, kAiRiskEngineMagic);
    put_pod(out, kAiRiskEngineContractVersion.major);
    put_pod(out, kAiRiskEngineContractVersion.minor);
    put_pod(out, kAiRiskEngineContractVersion.patch);

    put_pod(out, a.building_id.value());
    put_ts(out, a.assessed_at);
    put_pod(out, a.assessment_sequence);
    put_pod(out, static_cast<std::uint8_t>(a.severity));
    put_pod(out, static_cast<std::uint8_t>(a.priority));
    put_pod(out, static_cast<std::uint8_t>(a.threat_level));
    put_pod(out, a.overall_risk_score);
    put_pod(out, a.overall_medical_risk);
    put_pod(out, a.confidence);
    put_pod(out, a.total_people_at_risk);
    put_pod(out, a.vulnerable_people_at_risk);
    put_pod(out, static_cast<std::uint8_t>(a.primary_action));
    put_str(out, a.medical_summary);
    put_str(out, a.summary);

    put_pod(out, static_cast<std::uint32_t>(a.room_risks.size()));
    for (const auto& r : a.room_risks) {
        put_pod(out, r.building_id.value());
        put_pod(out, r.floor_id.value());
        put_pod(out, r.zone_id.value());
        put_pod(out, r.room_id.value());
        put_str(out, r.label);
        put_pod(out, static_cast<std::uint8_t>(r.severity));
        put_pod(out, static_cast<std::uint8_t>(r.priority));
        put_pod(out, static_cast<std::uint8_t>(r.threat_level));
        put_pod(out, r.risk_score);
        put_pod(out, r.escalation_factor);
        put_pod(out, r.confidence);
        put_pod(out, r.medical_risk.overall_medical_risk);
        put_pod(out, r.medical_risk.thermal_burn_risk);
        put_pod(out, r.medical_risk.smoke_inhalation_risk);
        put_pod(out, r.medical_risk.co_poisoning_risk);
        put_pod(out, r.medical_risk.crush_trauma_risk);
        put_pod(out, r.medical_risk.estimated_people_at_risk);
        put_pod(out, r.medical_risk.vulnerable_people_at_risk);
        put_str(out, r.medical_risk.triage_level);
        put_str(out, r.medical_risk.clinical_summary);
        put_pod(out, static_cast<std::uint8_t>(r.recommended_action));
        put_pod(out, static_cast<std::uint32_t>(r.required_resources.size()));
        for (const auto& req : r.required_resources) {
            put_req(out, req);
        }
        put_str(out, r.rationale);
    }

    put_pod(out, static_cast<std::uint32_t>(a.required_resources.size()));
    for (const auto& req : a.required_resources) {
        put_req(out, req);
    }

    put_pod(out, static_cast<std::uint32_t>(a.resource_allocations.size()));
    for (const auto& al : a.resource_allocations) {
        put_pod(out, al.allocation_id);
        put_pod(out, static_cast<std::uint8_t>(al.resource_kind));
        put_str(out, al.assigned_unit_label);
        put_pod(out, al.target_floor_id.value());
        put_pod(out, al.target_zone_id.value());
        put_pod(out, al.target_room_id.value());
        put_pod(out, al.units_allocated);
        put_pod(out, static_cast<std::uint8_t>(al.priority));
        put_str(out, al.mission_summary);
    }

    put_pod(out, static_cast<std::uint32_t>(a.unmet_resource_shortfalls.size()));
    for (const auto& sf : a.unmet_resource_shortfalls) {
        put_req(out, sf);
    }

    put_pod(out, static_cast<std::uint32_t>(a.command_suggestions.size()));
    for (const auto& cmd : a.command_suggestions) {
        put_pod(out, cmd.suggestion_id);
        put_str(out, cmd.target_role);
        put_pod(out, static_cast<std::uint8_t>(cmd.action));
        put_pod(out, static_cast<std::uint8_t>(cmd.priority));
        put_pod(out, cmd.confidence);
        put_pod(out, cmd.floor_id.value());
        put_pod(out, cmd.zone_id.value());
        put_pod(out, cmd.room_id.value());
        put_pod(out, cmd.urgency_window_s);
        put_str(out, cmd.command_text);
        put_str(out, cmd.reasoning);
    }

    const std::uint64_t csum = fnv1a_ai(out.data(), out.size());
    put_pod(out, csum);
    return out;
}

core::Result<BuildingRiskAssessment> AiRiskBinaryCodec::deserialize_assessment(
    const std::vector<std::uint8_t>& bytes) {
    if (bytes.size() < sizeof(std::uint32_t) + sizeof(std::uint64_t)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "AI risk frame truncated");
    }
    const std::size_t payload_end = bytes.size() - sizeof(std::uint64_t);
    std::uint64_t stored = 0U;
    std::memcpy(&stored, bytes.data() + payload_end, sizeof(std::uint64_t));
    if (fnv1a_ai(bytes.data(), payload_end) != stored) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "AI risk checksum mismatch");
    }

    const std::vector<std::uint8_t> body(
        bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(payload_end));
    std::size_t off = 0U;
    std::uint32_t magic = 0U;
    std::uint16_t maj = 0U;
    std::uint16_t min = 0U;
    std::uint16_t pat = 0U;
    if (!get_pod(body, off, magic) || magic != kAiRiskEngineMagic ||
        !get_pod(body, off, maj) || !get_pod(body, off, min) || !get_pod(body, off, pat) ||
        maj != kAiRiskEngineContractVersion.major) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid AI risk magic/version");
    }

    BuildingRiskAssessment a;
    std::uint64_t b = 0U;
    std::uint8_t sv = 0U;
    std::uint8_t pr = 0U;
    std::uint8_t tl = 0U;
    std::uint8_t pa = 0U;
    std::uint32_t rr_n = 0U;
    if (!get_pod(body, off, b) || !get_ts(body, off, a.assessed_at) ||
        !get_pod(body, off, a.assessment_sequence) || !get_pod(body, off, sv) ||
        !get_pod(body, off, pr) || !get_pod(body, off, tl) ||
        !get_pod(body, off, a.overall_risk_score) ||
        !get_pod(body, off, a.overall_medical_risk) || !get_pod(body, off, a.confidence) ||
        !get_pod(body, off, a.total_people_at_risk) ||
        !get_pod(body, off, a.vulnerable_people_at_risk) || !get_pod(body, off, pa) ||
        !get_str(body, off, a.medical_summary) || !get_str(body, off, a.summary) ||
        !get_pod(body, off, rr_n) || rr_n > 16384U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Truncated AI risk header");
    }
    a.building_id = domain::ids::BuildingId(b);
    a.severity = static_cast<IncidentSeverityClass>(sv);
    a.priority = static_cast<TacticalPriorityTier>(pr);
    a.threat_level = static_cast<ThreatLevel>(tl);
    a.primary_action = static_cast<RecommendedActionKind>(pa);

    a.room_risks.reserve(rr_n);
    for (std::uint32_t i = 0U; i < rr_n; ++i) {
        RoomRiskAssessment r;
        std::uint64_t rb = 0U;
        std::uint64_t rf = 0U;
        std::uint64_t rz = 0U;
        std::uint64_t rr = 0U;
        std::uint8_t rsv = 0U;
        std::uint8_t rpr = 0U;
        std::uint8_t rtl = 0U;
        std::uint8_t ract = 0U;
        std::uint32_t req_n = 0U;
        if (!get_pod(body, off, rb) || !get_pod(body, off, rf) || !get_pod(body, off, rz) ||
            !get_pod(body, off, rr) || !get_str(body, off, r.label) ||
            !get_pod(body, off, rsv) || !get_pod(body, off, rpr) || !get_pod(body, off, rtl) ||
            !get_pod(body, off, r.risk_score) || !get_pod(body, off, r.escalation_factor) ||
            !get_pod(body, off, r.confidence) ||
            !get_pod(body, off, r.medical_risk.overall_medical_risk) ||
            !get_pod(body, off, r.medical_risk.thermal_burn_risk) ||
            !get_pod(body, off, r.medical_risk.smoke_inhalation_risk) ||
            !get_pod(body, off, r.medical_risk.co_poisoning_risk) ||
            !get_pod(body, off, r.medical_risk.crush_trauma_risk) ||
            !get_pod(body, off, r.medical_risk.estimated_people_at_risk) ||
            !get_pod(body, off, r.medical_risk.vulnerable_people_at_risk) ||
            !get_str(body, off, r.medical_risk.triage_level) ||
            !get_str(body, off, r.medical_risk.clinical_summary) || !get_pod(body, off, ract) ||
            !get_pod(body, off, req_n) || req_n > 256U) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Truncated room risk record");
        }
        r.building_id = domain::ids::BuildingId(rb);
        r.floor_id = domain::ids::FloorId(rf);
        r.zone_id = domain::ids::ZoneId(rz);
        r.room_id = domain::ids::RoomId(rr);
        r.severity = static_cast<IncidentSeverityClass>(rsv);
        r.priority = static_cast<TacticalPriorityTier>(rpr);
        r.threat_level = static_cast<ThreatLevel>(rtl);
        r.recommended_action = static_cast<RecommendedActionKind>(ract);
        r.required_resources.reserve(req_n);
        for (std::uint32_t q = 0U; q < req_n; ++q) {
            ResourceRequirement req;
            if (!get_req(body, off, req)) {
                return core::Status::failure(core::ErrorCode::InvalidArgument,
                                             "Truncated room resource req");
            }
            r.required_resources.push_back(std::move(req));
        }
        if (!get_str(body, off, r.rationale)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Truncated room rationale");
        }
        a.room_risks.push_back(std::move(r));
    }

    std::uint32_t req_tot = 0U;
    if (!get_pod(body, off, req_tot) || req_tot > 8192U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid total requirements count");
    }
    a.required_resources.reserve(req_tot);
    for (std::uint32_t i = 0U; i < req_tot; ++i) {
        ResourceRequirement req;
        if (!get_req(body, off, req)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Truncated building requirement");
        }
        a.required_resources.push_back(std::move(req));
    }

    std::uint32_t al_cnt = 0U;
    if (!get_pod(body, off, al_cnt) || al_cnt > 8192U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid allocation count");
    }
    a.resource_allocations.reserve(al_cnt);
    for (std::uint32_t i = 0U; i < al_cnt; ++i) {
        ResourceAllocationItem al;
        std::uint8_t rk = 0U;
        std::uint64_t f = 0U;
        std::uint64_t z = 0U;
        std::uint64_t r = 0U;
        std::uint8_t ap = 0U;
        if (!get_pod(body, off, al.allocation_id) || !get_pod(body, off, rk) ||
            !get_str(body, off, al.assigned_unit_label) || !get_pod(body, off, f) ||
            !get_pod(body, off, z) || !get_pod(body, off, r) ||
            !get_pod(body, off, al.units_allocated) || !get_pod(body, off, ap) ||
            !get_str(body, off, al.mission_summary)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Truncated resource allocation");
        }
        al.resource_kind = static_cast<EmergencyResourceKind>(rk);
        al.target_floor_id = domain::ids::FloorId(f);
        al.target_zone_id = domain::ids::ZoneId(z);
        al.target_room_id = domain::ids::RoomId(r);
        al.priority = static_cast<TacticalPriorityTier>(ap);
        a.resource_allocations.push_back(std::move(al));
    }

    std::uint32_t sf_cnt = 0U;
    if (!get_pod(body, off, sf_cnt) || sf_cnt > 8192U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid shortfall count");
    }
    a.unmet_resource_shortfalls.reserve(sf_cnt);
    for (std::uint32_t i = 0U; i < sf_cnt; ++i) {
        ResourceRequirement sf;
        if (!get_req(body, off, sf)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Truncated shortfall record");
        }
        a.unmet_resource_shortfalls.push_back(std::move(sf));
    }

    std::uint32_t cmd_cnt = 0U;
    if (!get_pod(body, off, cmd_cnt) || cmd_cnt > 8192U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid command count");
    }
    a.command_suggestions.reserve(cmd_cnt);
    for (std::uint32_t i = 0U; i < cmd_cnt; ++i) {
        CommandSuggestion cmd;
        std::uint8_t act = 0U;
        std::uint8_t cp = 0U;
        std::uint64_t f = 0U;
        std::uint64_t z = 0U;
        std::uint64_t r = 0U;
        if (!get_pod(body, off, cmd.suggestion_id) || !get_str(body, off, cmd.target_role) ||
            !get_pod(body, off, act) || !get_pod(body, off, cp) ||
            !get_pod(body, off, cmd.confidence) || !get_pod(body, off, f) ||
            !get_pod(body, off, z) || !get_pod(body, off, r) ||
            !get_pod(body, off, cmd.urgency_window_s) || !get_str(body, off, cmd.command_text) ||
            !get_str(body, off, cmd.reasoning)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Truncated command suggestion");
        }
        cmd.action = static_cast<RecommendedActionKind>(act);
        cmd.priority = static_cast<TacticalPriorityTier>(cp);
        cmd.floor_id = domain::ids::FloorId(f);
        cmd.zone_id = domain::ids::ZoneId(z);
        cmd.room_id = domain::ids::RoomId(r);
        a.command_suggestions.push_back(std::move(cmd));
    }

    if (off != body.size()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Trailing bytes in AI risk frame");
    }
    return a;
}

std::string AiRiskBinaryCodec::to_json(const BuildingRiskAssessment& a) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(4);
    oss << "{\"building_id\":" << a.building_id.value()
        << ",\"sequence\":" << a.assessment_sequence
        << ",\"severity\":\"" << to_string(a.severity) << "\""
        << ",\"priority\":\"" << to_string(a.priority) << "\""
        << ",\"threat_level\":\"" << to_string(a.threat_level) << "\""
        << ",\"overall_risk_score\":" << a.overall_risk_score
        << ",\"overall_medical_risk\":" << a.overall_medical_risk
        << ",\"primary_action\":\"" << to_string(a.primary_action) << "\""
        << ",\"allocations\":" << a.resource_allocations.size()
        << ",\"shortfalls\":" << a.unmet_resource_shortfalls.size()
        << ",\"commands\":[";
    for (std::size_t i = 0U; i < a.command_suggestions.size(); ++i) {
        if (i > 0U) {
            oss << ",";
        }
        const auto& c = a.command_suggestions[i];
        oss << "{\"role\":\"" << c.target_role << "\""
            << ",\"action\":\"" << to_string(c.action) << "\""
            << ",\"priority\":\"" << to_string(c.priority) << "\""
            << ",\"room_id\":" << c.room_id.value()
            << ",\"urgency_s\":" << c.urgency_window_s
            << "}";
    }
    oss << "]}";
    return oss.str();
}

} // namespace firevision::sensors
