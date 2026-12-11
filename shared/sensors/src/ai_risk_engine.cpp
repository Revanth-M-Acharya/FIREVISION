#include "firevision/sensors/ai_risk_engine.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <sstream>
#include <utility>

namespace firevision::sensors {

namespace {

double clamp01(double v) noexcept {
    if (!std::isfinite(v)) {
        return 0.0;
    }
    return std::min(1.0, std::max(0.0, v));
}

class FnAiRiskSink final : public IAiRiskAssessmentSink {
public:
    FnAiRiskSink(std::string name,
                 std::function<core::Status(const BuildingRiskAssessment&)> cb)
        : name_(std::move(name)), cb_(std::move(cb)) {}

    [[nodiscard]] std::string sink_name() const override { return name_; }
    [[nodiscard]] core::Status on_risk_assessed(
        const BuildingRiskAssessment& assessment) override {
        if (cb_) {
            return cb_(assessment);
        }
        return core::Status::success();
    }

private:
    std::string name_;
    std::function<core::Status(const BuildingRiskAssessment&)> cb_;
};

ThreatLevel classify_threat(double score, const AiRiskEngineConfig& cfg) noexcept {
    if (score >= cfg.extreme_threat_threshold) {
        return ThreatLevel::Extreme;
    }
    if (score >= cfg.severe_threat_threshold) {
        return ThreatLevel::Severe;
    }
    if (score >= cfg.high_threat_threshold) {
        return ThreatLevel::High;
    }
    if (score >= 0.30) {
        return ThreatLevel::Moderate;
    }
    if (score >= 0.12) {
        return ThreatLevel::Low;
    }
    return ThreatLevel::None;
}

IncidentSeverityClass classify_severity(double max_risk,
                                        std::size_t critical_rooms,
                                        std::uint32_t vulnerable_exposed) noexcept {
    if (max_risk >= 0.90 || (critical_rooms >= 3U && vulnerable_exposed > 0U)) {
        return IncidentSeverityClass::Catastrophic;
    }
    if (max_risk >= 0.72 || critical_rooms >= 2U) {
        return IncidentSeverityClass::MajorEmergency;
    }
    if (max_risk >= 0.48 || critical_rooms == 1U) {
        return IncidentSeverityClass::Escalating;
    }
    if (max_risk >= 0.20) {
        return IncidentSeverityClass::Localized;
    }
    return IncidentSeverityClass::Minor;
}

std::string unit_prefix_for(EmergencyResourceKind k) {
    switch (k) {
        case EmergencyResourceKind::FireEngineCrew: return "ENG";
        case EmergencyResourceKind::LadderTruckTeam: return "LAD";
        case EmergencyResourceKind::SearchAndRescueSquad: return "RESCUE";
        case EmergencyResourceKind::MedicalEMTUnit: return "MED";
        case EmergencyResourceKind::HazmatUnit: return "HAZMAT";
        case EmergencyResourceKind::CommandPostUnit: return "CMD";
        case EmergencyResourceKind::UtilityIsolationTech: return "UTIL";
        case EmergencyResourceKind::DroneReconUnit: return "DRONE";
    }
    return "UNIT";
}

std::uint32_t& pool_slot(AvailableResourcePool& pool, EmergencyResourceKind k) noexcept {
    switch (k) {
        case EmergencyResourceKind::FireEngineCrew: return pool.fire_engine_crews;
        case EmergencyResourceKind::LadderTruckTeam: return pool.ladder_teams;
        case EmergencyResourceKind::SearchAndRescueSquad: return pool.rescue_squads;
        case EmergencyResourceKind::MedicalEMTUnit: return pool.medical_emt_units;
        case EmergencyResourceKind::HazmatUnit: return pool.hazmat_units;
        case EmergencyResourceKind::CommandPostUnit: return pool.command_post_units;
        case EmergencyResourceKind::UtilityIsolationTech: return pool.utility_techs;
        case EmergencyResourceKind::DroneReconUnit: return pool.drone_units;
    }
    return pool.fire_engine_crews;
}

const char* role_for_action(RecommendedActionKind a) noexcept {
    switch (a) {
        case RecommendedActionKind::DeploySearchAndRescue:
        case RecommendedActionKind::AssistVulnerableEvacuation:
            return "RescueLead";
        case RecommendedActionKind::MedicalTriageAndExtract:
            return "MedicalLead";
        case RecommendedActionKind::IsolateElectricalAndUtilities:
            return "UtilityOps";
        case RecommendedActionKind::HazardousExplosionStandBack:
        case RecommendedActionKind::EstablishCollapsePerimeter:
        case RecommendedActionKind::InspectSensorConflict:
            return "SafetyOfficer";
        case RecommendedActionKind::SuppressFireAndCloseFireDoors:
        case RecommendedActionKind::VentilateSmokeZone:
        case RecommendedActionKind::ExecuteMassEvacuation:
        case RecommendedActionKind::ContinueMonitoring:
            break;
    }
    return "IncidentCommander";
}

} // namespace

// --- ScopedAiRiskSink ---

ScopedAiRiskSink::ScopedAiRiskSink(AiRiskAssessmentEngine* engine,
                                   std::uint64_t sink_id) noexcept
    : engine_(engine), id_(sink_id) {}

ScopedAiRiskSink::~ScopedAiRiskSink() {
    unregister();
}

ScopedAiRiskSink::ScopedAiRiskSink(ScopedAiRiskSink&& other) noexcept
    : engine_(other.engine_), id_(other.id_) {
    other.engine_ = nullptr;
    other.id_ = 0U;
}

ScopedAiRiskSink& ScopedAiRiskSink::operator=(ScopedAiRiskSink&& other) noexcept {
    if (this != &other) {
        unregister();
        engine_ = other.engine_;
        id_ = other.id_;
        other.engine_ = nullptr;
        other.id_ = 0U;
    }
    return *this;
}

bool ScopedAiRiskSink::is_active() const noexcept {
    return engine_ != nullptr && id_ != 0U;
}

void ScopedAiRiskSink::unregister() noexcept {
    if (engine_ != nullptr && id_ != 0U) {
        engine_->unregister_sink(id_);
    }
    engine_ = nullptr;
    id_ = 0U;
}

// --- AiRiskAssessmentEngine ---

AiRiskAssessmentEngine::AiRiskAssessmentEngine(AiRiskEngineConfig config,
                                               std::string instance_id,
                                               const time::TimeProvider* time_provider)
    : config_(std::move(config)),
      instance_id_(instance_id.empty() ? "ai-risk-engine" : std::move(instance_id)),
      time_provider_(time_provider != nullptr ? time_provider : &default_time_) {}

AiRiskAssessmentEngine::~AiRiskAssessmentEngine() = default;

time::Timestamp AiRiskAssessmentEngine::current_timestamp() const noexcept {
    if (time_provider_ != nullptr) {
        return time_provider_->steady_clock().now();
    }
    return time::Timestamp(1000ULL, time::ClockDomain::Steady);
}

core::Status AiRiskAssessmentEngine::on_fire_prediction_updated(
    const FirePredictionResult& result) {
    std::lock_guard<std::mutex> lock(mutex_);
    cached_prediction_ = result;
    return core::Status::success();
}

core::Status AiRiskAssessmentEngine::on_occupancy_updated(
    const OccupancyIntelligenceSnapshot& snapshot) {
    std::lock_guard<std::mutex> lock(mutex_);
    cached_occupancy_ = snapshot;
    return core::Status::success();
}

core::Status AiRiskAssessmentEngine::on_fusion_updated(const FusionZoneSummary& summary) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& s : cached_fusion_) {
        if (s.scope == summary.scope) {
            s = summary;
            return core::Status::success();
        }
    }
    if (cached_fusion_.size() < 4096U) {
        cached_fusion_.push_back(summary);
    }
    return core::Status::success();
}

core::Status AiRiskAssessmentEngine::on_hazard_updated(
    const BuildingHazardSnapshot& snapshot) {
    auto res = assess(snapshot);
    return res.status();
}

core::Result<BuildingRiskAssessment> AiRiskAssessmentEngine::assess(
    const BuildingHazardSnapshot& hazard_snapshot,
    const std::optional<FirePredictionResult>& fire_prediction,
    const std::optional<OccupancyIntelligenceSnapshot>& occupancy,
    const std::optional<AvailableResourcePool>& pool_override) {
    const AiRiskEngineConfig cfg = config();
    if (hazard_snapshot.room_assessments.size() > cfg.max_rooms) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Room count exceeds AiRiskEngineConfig max_rooms");
    }

    const time::Timestamp t0 = current_timestamp();
    std::optional<FirePredictionResult> pred_opt = fire_prediction;
    std::optional<OccupancyIntelligenceSnapshot> occ_opt = occupancy;
    std::vector<FusionZoneSummary> fus_copy;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!pred_opt.has_value()) {
            pred_opt = cached_prediction_;
        }
        if (!occ_opt.has_value()) {
            occ_opt = cached_occupancy_;
        }
        fus_copy = cached_fusion_;
    }

    const HorizonSpreadPrediction* pred_5m =
        pred_opt.has_value() ? pred_opt->horizon_prediction(PredictionHorizon::FiveMinutes)
                             : nullptr;
    const HorizonSpreadPrediction* pred_1m =
        pred_opt.has_value() ? pred_opt->horizon_prediction(PredictionHorizon::OneMinute)
                             : nullptr;

    // Index occupancy stats per room & zone
    struct OccRoomStat {
        std::uint32_t total_people{0U};
        std::uint32_t vulnerable{0U};
        std::uint32_t stalled{0U};
        std::uint32_t firefighters{0U};
    };
    std::map<domain::ids::RoomId, OccRoomStat> occ_by_room;
    std::map<domain::ids::ZoneId, OccRoomStat> occ_by_zone;
    if (occ_opt.has_value()) {
        for (const auto& t : occ_opt->tracks) {
            if (t.evacuated) {
                continue;
            }
            auto apply_to = [&](OccRoomStat& st) {
                if (t.role == TrackedPersonRole::Firefighter) {
                    st.firefighters += t.group_count;
                } else {
                    st.total_people += t.group_count;
                    if (is_vulnerable_role(t.role)) {
                        st.vulnerable += t.group_count;
                    }
                    if (t.movement_state == MovementState::Stalled ||
                        t.movement_state == MovementState::Trapped) {
                        st.stalled += t.group_count;
                    }
                }
            };
            if (t.room_id.is_valid()) {
                apply_to(occ_by_room[t.room_id]);
            } else if (t.zone_id.is_valid()) {
                apply_to(occ_by_zone[t.zone_id]);
            }
        }
    }

    std::map<domain::ids::ZoneId, const FusionZoneSummary*> fusion_by_zone;
    for (const auto& fs : fus_copy) {
        if (fs.scope.zone_id.is_valid()) {
            fusion_by_zone[fs.scope.zone_id] = &fs;
        }
    }

    BuildingRiskAssessment out;
    out.building_id = hazard_snapshot.building_id;
    out.assessed_at =
        hazard_snapshot.assessed_at.nanoseconds() > 0U ? hazard_snapshot.assessed_at : t0;
    out.assessment_sequence = next_seq_.fetch_add(1U, std::memory_order_relaxed);
    out.room_risks.reserve(hazard_snapshot.room_assessments.size());

    std::size_t critical_room_cnt = 0U;
    double max_room_risk = 0.0;
    double max_med_risk = 0.0;
    double conf_sum = 0.0;
    TacticalPriorityTier max_prio = TacticalPriorityTier::Routine;
    RecommendedActionKind primary_act = RecommendedActionKind::ContinueMonitoring;

    std::vector<ResourceRequirement> all_reqs;

    for (const auto& hz : hazard_snapshot.room_assessments) {
        RoomRiskAssessment rr;
        rr.building_id = hz.building_id;
        rr.floor_id = hz.floor_id;
        rr.zone_id = hz.zone_id;
        rr.room_id = hz.room_id;
        rr.label = hz.label;
        rr.confidence = hz.confidence;

        // Escalation factor from FireBehaviourPredictor 1m/5m horizon
        double esc = 0.0;
        std::optional<double> arrival_s;
        if (pred_1m != nullptr) {
            if (const auto* rp = pred_1m->find_room(hz.room_id)) {
                esc = std::max(esc, rp->ignition_probability * 0.8 + rp->flashover_risk * 0.2);
                arrival_s = rp->arrival_time_s;
            }
        }
        if (pred_5m != nullptr) {
            if (const auto* rp5 = pred_5m->find_room(hz.room_id)) {
                esc = std::max(esc, rp5->ignition_probability * 0.65);
                if (!arrival_s.has_value()) {
                    arrival_s = rp5->arrival_time_s;
                }
            }
        }
        rr.escalation_factor = clamp01(esc);

        // Occupancy exposure stats
        OccRoomStat os;
        if (occ_by_room.count(hz.room_id) > 0U) {
            os = occ_by_room[hz.room_id];
        } else if (hz.zone_id.is_valid() && occ_by_zone.count(hz.zone_id) > 0U) {
            os = occ_by_zone[hz.zone_id];
        } else if (hz.occupancy_risk > 0.10) {
            os.total_people = 1U;
        }

        // Fusion conflict adjustment
        bool has_conflict = false;
        const auto fit = fusion_by_zone.find(hz.zone_id);
        if (fit != fusion_by_zone.end() && fit->second != nullptr) {
            has_conflict = fit->second->any_conflict;
            rr.confidence = clamp01(std::min(rr.confidence, fit->second->overall_reliability));
        }

        // Combined room risk score
        const double inst_peak =
            std::max({hz.hazard_score, hz.occupancy_risk, hz.evacuation_score});
        rr.risk_score = clamp01(
            inst_peak * (1.0 - cfg.escalation_lookahead_weight) +
            std::max(inst_peak, rr.escalation_factor) * cfg.escalation_lookahead_weight);
        if (os.stalled > 0U || os.vulnerable > 0U) {
            if (hz.hazard_score > 0.25) {
                rr.risk_score = clamp01(std::max(rr.risk_score, hz.occupancy_risk + 0.08));
            }
        }

        // Medical Risk Assessment
        MedicalRiskAssessment mr;
        mr.thermal_burn_risk = clamp01(0.75 * hz.heat_score + 0.25 * rr.escalation_factor);
        mr.smoke_inhalation_risk = clamp01(0.85 * hz.smoke_score + 0.15 * hz.visibility_risk_score);
        mr.co_poisoning_risk = hz.co_score;
        mr.crush_trauma_risk = clamp01(std::max(hz.collapse_risk, 0.85 * hz.explosion_risk));
        mr.estimated_people_at_risk = (hz.hazard_score >= 0.20) ? os.total_people : 0U;
        mr.vulnerable_people_at_risk = (hz.hazard_score >= 0.15) ? os.vulnerable : 0U;

        const double clin_peak =
            std::max({mr.thermal_burn_risk, mr.smoke_inhalation_risk, mr.co_poisoning_risk,
                      mr.crush_trauma_risk});
        const double vuln_boost = (mr.vulnerable_people_at_risk > 0U && clin_peak > 0.20)
                                      ? 0.14
                                      : 0.0;
        mr.overall_medical_risk = clamp01(clin_peak + vuln_boost);
        if (mr.estimated_people_at_risk > 2U && mr.overall_medical_risk >= 0.78) {
            mr.triage_level = "IMMEDIATE_MASS_CASUALTY";
        } else if (mr.overall_medical_risk >= 0.70 ||
                   (mr.vulnerable_people_at_risk > 0U && clin_peak >= 0.45)) {
            mr.triage_level = "RED";
        } else if (mr.overall_medical_risk >= 0.40) {
            mr.triage_level = "YELLOW";
        } else if (mr.overall_medical_risk >= 0.15) {
            mr.triage_level = "GREEN";
        } else {
            mr.triage_level = "NONE";
        }
        mr.clinical_summary =
            "triage=" + mr.triage_level + " exposed=" +
            std::to_string(mr.estimated_people_at_risk);
        rr.medical_risk = std::move(mr);

        // Tactical Action & Priority Inference Rule Tree
        if (os.stalled > 0U && hz.hazard_score >= 0.30) {
            rr.recommended_action = RecommendedActionKind::DeploySearchAndRescue;
            rr.priority = TacticalPriorityTier::CriticalLifeSafety;
            rr.rationale = "Stalled/trapped occupants exposed to rising hazard";
        } else if (hz.explosion_risk >= 0.65) {
            rr.recommended_action = RecommendedActionKind::HazardousExplosionStandBack;
            rr.priority = (os.total_people > 0U)
                              ? TacticalPriorityTier::CriticalLifeSafety
                              : TacticalPriorityTier::Immediate;
            rr.rationale = "Explosive gas / blast overpressure risk requires perimeter stand-back";
        } else if (hz.collapse_risk >= 0.60) {
            rr.recommended_action = RecommendedActionKind::EstablishCollapsePerimeter;
            rr.priority = (os.total_people > 0U || os.firefighters > 0U)
                              ? TacticalPriorityTier::CriticalLifeSafety
                              : TacticalPriorityTier::Immediate;
            rr.rationale = "Imminent structural thermal weakening / collapse hazard";
        } else if (rr.medical_risk.triage_level == "IMMEDIATE_MASS_CASUALTY" ||
                   (os.vulnerable > 0U && rr.medical_risk.overall_medical_risk >= 0.55)) {
            rr.recommended_action = RecommendedActionKind::MedicalTriageAndExtract;
            rr.priority = TacticalPriorityTier::CriticalLifeSafety;
            rr.rationale = "High clinical burn/CO/smoke exposure with vulnerable occupants";
        } else if (hz.electrical_risk >= 0.65 && hz.water_risk >= 0.50) {
            rr.recommended_action = RecommendedActionKind::IsolateElectricalAndUtilities;
            rr.priority = TacticalPriorityTier::Immediate;
            rr.rationale = "Active water flooding near energized electrical fault";
        } else if (hz.heat_score >= 0.50 || hz.severity >= RoomHazardSeverity::Severe) {
            rr.recommended_action = (os.total_people > 0U)
                                        ? RecommendedActionKind::ExecuteMassEvacuation
                                        : RecommendedActionKind::SuppressFireAndCloseFireDoors;
            rr.priority = (os.total_people > 0U)
                              ? TacticalPriorityTier::CriticalLifeSafety
                              : TacticalPriorityTier::Immediate;
            rr.rationale = (os.total_people > 0U)
                               ? "Active thermal growth requires immediate evacuation & suppression"
                               : "Active fire growth requires direct suppression & door isolation";
        } else if (os.vulnerable > 0U && hz.evacuation_score >= 0.35) {
            rr.recommended_action = RecommendedActionKind::AssistVulnerableEvacuation;
            rr.priority = TacticalPriorityTier::Urgent;
            rr.rationale = "Vulnerable occupants require assisted egress before smoke arrival";
        } else if (hz.smoke_score >= 0.35) {
            rr.recommended_action = RecommendedActionKind::VentilateSmokeZone;
            rr.priority = TacticalPriorityTier::Urgent;
            rr.rationale = "Smoke obscuration requires positive-pressure ventilation";
        } else if (has_conflict && rr.risk_score >= 0.20) {
            rr.recommended_action = RecommendedActionKind::InspectSensorConflict;
            rr.priority = TacticalPriorityTier::Monitor;
            rr.rationale = "Sensor fusion disagreement detected; dispatch recon verification";
        } else {
            rr.recommended_action = RecommendedActionKind::ContinueMonitoring;
            rr.priority = (rr.risk_score >= 0.15)
                              ? TacticalPriorityTier::Monitor
                              : TacticalPriorityTier::Routine;
            rr.rationale = "Conditions nominal";
        }

        rr.threat_level = classify_threat(rr.risk_score, cfg);
        rr.severity = classify_severity(rr.risk_score, (rr.priority >= TacticalPriorityTier::Immediate) ? 1U : 0U,
                                        rr.medical_risk.vulnerable_people_at_risk);
        if (rr.priority >= TacticalPriorityTier::Immediate) {
            ++critical_room_cnt;
        }

        // Infer Required Resources per room
        auto add_req = [&](EmergencyResourceKind kind, std::uint32_t units, const std::string& why) {
            if (units == 0U) {
                return;
            }
            ResourceRequirement req{kind, units, rr.floor_id, rr.zone_id, rr.room_id, rr.priority, why};
            rr.required_resources.push_back(req);
            all_reqs.push_back(std::move(req));
        };

        switch (rr.recommended_action) {
            case RecommendedActionKind::DeploySearchAndRescue:
                add_req(EmergencyResourceKind::SearchAndRescueSquad, 1U, rr.rationale);
                add_req(EmergencyResourceKind::MedicalEMTUnit,
                        os.vulnerable > 0U ? 2U : 1U, "Immediate victim extraction & triage");
                if (hz.heat_score >= 0.45) {
                    add_req(EmergencyResourceKind::FireEngineCrew, 1U, "Protect rescue corridor");
                }
                break;
            case RecommendedActionKind::MedicalTriageAndExtract:
                add_req(EmergencyResourceKind::MedicalEMTUnit,
                        (os.total_people > 3U) ? 2U : 1U, rr.rationale);
                add_req(EmergencyResourceKind::SearchAndRescueSquad, 1U, "Assisted patient carry");
                break;
            case RecommendedActionKind::HazardousExplosionStandBack:
                add_req(EmergencyResourceKind::HazmatUnit, 1U, rr.rationale);
                add_req(EmergencyResourceKind::UtilityIsolationTech, 1U, "Shut gas supply mains");
                add_req(EmergencyResourceKind::DroneReconUnit, 1U, "Uncrewed blast perimeter recon");
                break;
            case RecommendedActionKind::EstablishCollapsePerimeter:
                add_req(EmergencyResourceKind::LadderTruckTeam, 1U, rr.rationale);
                add_req(EmergencyResourceKind::CommandPostUnit, 1U, "Enforce structural exclusion");
                break;
            case RecommendedActionKind::IsolateElectricalAndUtilities:
                add_req(EmergencyResourceKind::UtilityIsolationTech, 1U, rr.rationale);
                break;
            case RecommendedActionKind::ExecuteMassEvacuation:
                add_req(EmergencyResourceKind::FireEngineCrew, 1U, rr.rationale);
                add_req(EmergencyResourceKind::LadderTruckTeam, 1U, "Secondary egress opening");
                if (rr.medical_risk.overall_medical_risk >= 0.45) {
                    add_req(EmergencyResourceKind::MedicalEMTUnit, 1U, "Triage evacuees");
                }
                break;
            case RecommendedActionKind::SuppressFireAndCloseFireDoors:
                add_req(EmergencyResourceKind::FireEngineCrew, 1U, rr.rationale);
                break;
            case RecommendedActionKind::AssistVulnerableEvacuation:
                add_req(EmergencyResourceKind::SearchAndRescueSquad, 1U, rr.rationale);
                add_req(EmergencyResourceKind::MedicalEMTUnit, 1U, "Standby medical support");
                break;
            case RecommendedActionKind::VentilateSmokeZone:
                add_req(EmergencyResourceKind::LadderTruckTeam, 1U, rr.rationale);
                break;
            case RecommendedActionKind::InspectSensorConflict:
                add_req(EmergencyResourceKind::DroneReconUnit, 1U, rr.rationale);
                break;
            case RecommendedActionKind::ContinueMonitoring:
                break;
        }

        max_room_risk = std::max(max_room_risk, rr.risk_score);
        max_med_risk = std::max(max_med_risk, rr.medical_risk.overall_medical_risk);
        out.total_people_at_risk += rr.medical_risk.estimated_people_at_risk;
        out.vulnerable_people_at_risk += rr.medical_risk.vulnerable_people_at_risk;
        conf_sum += rr.confidence;
        if (static_cast<std::uint8_t>(rr.priority) > static_cast<std::uint8_t>(max_prio)) {
            max_prio = rr.priority;
            primary_act = rr.recommended_action;
        } else if (rr.priority == max_prio && rr.risk_score >= max_room_risk) {
            primary_act = rr.recommended_action;
        }

        out.room_risks.push_back(std::move(rr));
    }

    out.overall_risk_score = max_room_risk;
    out.overall_medical_risk = max_med_risk;
    out.priority = max_prio;
    out.primary_action = primary_act;
    out.threat_level = classify_threat(out.overall_risk_score, cfg);
    out.severity = classify_severity(out.overall_risk_score, critical_room_cnt,
                                     out.vulnerable_people_at_risk);
    out.confidence = out.room_risks.empty()
                         ? 1.0
                         : clamp01(conf_sum / static_cast<double>(out.room_risks.size()));

    // Sort all resource requirements highest priority first, then assign from pool
    std::sort(all_reqs.begin(), all_reqs.end(),
              [](const ResourceRequirement& a, const ResourceRequirement& b) {
                  if (a.priority != b.priority) {
                      return static_cast<std::uint8_t>(a.priority) >
                             static_cast<std::uint8_t>(b.priority);
                  }
                  return a.target_room_id.value() < b.target_room_id.value();
              });
    out.required_resources = all_reqs;

    AvailableResourcePool remaining =
        pool_override.has_value() ? *pool_override : cfg.available_resources;
    std::map<EmergencyResourceKind, std::uint32_t> unit_seq;

    for (const auto& req : all_reqs) {
        std::uint32_t& avail = pool_slot(remaining, req.kind);
        const std::uint32_t grant = std::min(avail, req.units_needed);
        if (grant > 0U) {
            avail -= grant;
            ResourceAllocationItem item;
            item.allocation_id = next_alloc_id_.fetch_add(1U, std::memory_order_relaxed);
            item.resource_kind = req.kind;
            const auto seq_no = ++unit_seq[req.kind];
            item.assigned_unit_label = unit_prefix_for(req.kind) + "-" + std::to_string(seq_no);
            item.target_floor_id = req.target_floor_id;
            item.target_zone_id = req.target_zone_id;
            item.target_room_id = req.target_room_id;
            item.units_allocated = grant;
            item.priority = req.priority;
            item.mission_summary = req.rationale;
            out.resource_allocations.push_back(std::move(item));
        }
        if (grant < req.units_needed) {
            ResourceRequirement deficit = req;
            deficit.units_needed = req.units_needed - grant;
            out.unmet_resource_shortfalls.push_back(std::move(deficit));
        }
    }

    // Generate ordered Command Suggestions for commanders and branch leads
    for (const auto& rr : out.room_risks) {
        if (rr.recommended_action == RecommendedActionKind::ContinueMonitoring) {
            continue;
        }
        CommandSuggestion cmd;
        cmd.suggestion_id = next_cmd_id_.fetch_add(1U, std::memory_order_relaxed);
        cmd.target_role = role_for_action(rr.recommended_action);
        cmd.action = rr.recommended_action;
        cmd.priority = rr.priority;
        cmd.confidence = rr.confidence;
        cmd.floor_id = rr.floor_id;
        cmd.zone_id = rr.zone_id;
        cmd.room_id = rr.room_id;
        cmd.urgency_window_s =
            (rr.priority == TacticalPriorityTier::CriticalLifeSafety)
                ? 30.0
                : (rr.priority == TacticalPriorityTier::Immediate
                       ? 60.0
                       : (rr.priority == TacticalPriorityTier::Urgent ? 120.0 : 300.0));
        cmd.command_text =
            std::string(to_string(rr.recommended_action)) + " at Room " +
            std::to_string(rr.room_id.value()) + " (" +
            (rr.label.empty() ? "Sector" : rr.label) + ")";
        cmd.reasoning = rr.rationale;
        out.command_suggestions.push_back(std::move(cmd));
    }

    if (cfg.request_mutual_aid_on_shortfall && !out.unmet_resource_shortfalls.empty()) {
        CommandSuggestion ma;
        ma.suggestion_id = next_cmd_id_.fetch_add(1U, std::memory_order_relaxed);
        ma.target_role = "IncidentCommander";
        ma.action = RecommendedActionKind::DeploySearchAndRescue;
        ma.priority = out.priority;
        ma.confidence = out.confidence;
        ma.urgency_window_s = 45.0;
        ma.command_text =
            "Request Mutual Aid Dispatch (" +
            std::to_string(out.unmet_resource_shortfalls.size()) +
            " unmet resource deficits)";
        ma.reasoning = "Local resource pool exhausted by concurrent high-priority rooms";
        out.command_suggestions.push_back(std::move(ma));
    }

    std::sort(out.command_suggestions.begin(), out.command_suggestions.end(),
              [](const CommandSuggestion& a, const CommandSuggestion& b) {
                  if (a.priority != b.priority) {
                      return static_cast<std::uint8_t>(a.priority) >
                             static_cast<std::uint8_t>(b.priority);
                  }
                  if (a.urgency_window_s != b.urgency_window_s) {
                      return a.urgency_window_s < b.urgency_window_s;
                  }
                  return a.suggestion_id < b.suggestion_id;
              });

    std::ostringstream moss;
    moss << std::fixed;
    moss.precision(2);
    moss << "max_medical=" << out.overall_medical_risk
         << " exposed=" << out.total_people_at_risk
         << " vulnerable=" << out.vulnerable_people_at_risk;
    out.medical_summary = moss.str();

    std::ostringstream soss;
    soss << std::fixed;
    soss.precision(2);
    soss << "Building " << out.building_id.value()
         << " [" << to_string(out.severity) << " / Threat=" << to_string(out.threat_level)
         << " / Priority=" << to_string(out.priority) << "] risk=" << out.overall_risk_score
         << " cmds=" << out.command_suggestions.size()
         << " allocs=" << out.resource_allocations.size();
    out.summary = soss.str();

    {
        std::lock_guard<std::mutex> lock(mutex_);
        latest_assessment_ = out;
    }

    const time::Timestamp t1 = current_timestamp();
    const std::uint64_t lat =
        (t1.nanoseconds() >= t0.nanoseconds()) ? (t1.nanoseconds() - t0.nanoseconds()) : 0U;
    record_latency(lat, out.room_risks.size(), out.command_suggestions.size(),
                   out.unmet_resource_shortfalls.size());
    notify_sinks(out);
    return out;
}

std::optional<BuildingRiskAssessment> AiRiskAssessmentEngine::latest_assessment() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return latest_assessment_;
}

std::uint64_t AiRiskAssessmentEngine::register_sink(IAiRiskAssessmentSink* sink) {
    if (sink == nullptr) {
        return 0U;
    }
    const std::uint64_t sid = next_sink_id_.fetch_add(1U, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.push_back(SinkEntry{sid, sink, nullptr, true});
    return sid;
}

ScopedAiRiskSink AiRiskAssessmentEngine::register_sink_scoped(IAiRiskAssessmentSink* sink) {
    return ScopedAiRiskSink(this, register_sink(sink));
}

ScopedAiRiskSink AiRiskAssessmentEngine::register_sink_fn(
    std::string name,
    std::function<core::Status(const BuildingRiskAssessment&)> callback) {
    if (!callback) {
        return ScopedAiRiskSink{};
    }
    auto owned = std::make_shared<FnAiRiskSink>(std::move(name), std::move(callback));
    const std::uint64_t sid = next_sink_id_.fetch_add(1U, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.push_back(SinkEntry{sid, nullptr, std::move(owned), true});
    return ScopedAiRiskSink(this, sid);
}

void AiRiskAssessmentEngine::unregister_sink(std::uint64_t sink_id) noexcept {
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.erase(std::remove_if(sinks_.begin(), sinks_.end(),
                                [sink_id](const SinkEntry& e) { return e.id == sink_id; }),
                 sinks_.end());
}

void AiRiskAssessmentEngine::set_config(AiRiskEngineConfig config) {
    std::lock_guard<std::mutex> lock(mutex_);
    config_ = std::move(config);
}

AiRiskEngineConfig AiRiskAssessmentEngine::config() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return config_;
}

AiRiskEngineMetrics AiRiskAssessmentEngine::metrics() const noexcept {
    AiRiskEngineMetrics m;
    m.assessments_computed = assessments_computed_.load(std::memory_order_relaxed);
    m.room_risks_inferred = room_risks_inferred_.load(std::memory_order_relaxed);
    m.commands_generated = commands_generated_.load(std::memory_order_relaxed);
    m.mutual_aid_shortfalls = mutual_aid_shortfalls_.load(std::memory_order_relaxed);
    m.sinks_notified = sinks_notified_.load(std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(latency_mutex_);
        m.min_latency_ns = min_latency_ns_;
        m.max_latency_ns = max_latency_ns_;
        m.total_latency_ns = total_latency_ns_;
    }
    return m;
}

void AiRiskAssessmentEngine::notify_sinks(const BuildingRiskAssessment& assessment) {
    std::vector<SinkEntry> snap;
    {
        std::lock_guard<std::mutex> lock(sink_mutex_);
        snap = sinks_;
    }
    for (const auto& e : snap) {
        if (!e.active) {
            continue;
        }
        IAiRiskAssessmentSink* target = e.owned_sink ? e.owned_sink.get() : e.external_sink;
        if (target != nullptr) {
            (void)target->on_risk_assessed(assessment);
            sinks_notified_.fetch_add(1U, std::memory_order_relaxed);
        }
    }
}

void AiRiskAssessmentEngine::record_latency(std::uint64_t ns,
                                            std::size_t rooms,
                                            std::size_t cmds,
                                            std::size_t shortfalls) noexcept {
    assessments_computed_.fetch_add(1U, std::memory_order_relaxed);
    room_risks_inferred_.fetch_add(static_cast<std::uint64_t>(rooms), std::memory_order_relaxed);
    commands_generated_.fetch_add(static_cast<std::uint64_t>(cmds), std::memory_order_relaxed);
    mutual_aid_shortfalls_.fetch_add(static_cast<std::uint64_t>(shortfalls),
                                     std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(latency_mutex_);
    if (min_latency_ns_ == 0U || ns < min_latency_ns_) {
        min_latency_ns_ = ns;
    }
    if (ns > max_latency_ns_) {
        max_latency_ns_ = ns;
    }
    total_latency_ns_ += ns;
}

} // namespace firevision::sensors
