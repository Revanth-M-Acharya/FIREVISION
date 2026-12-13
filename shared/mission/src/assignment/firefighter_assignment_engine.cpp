#include "firevision/mission/assignment/firefighter_assignment_engine.hpp"

#include <algorithm>
#include <limits>
#include <sstream>
#include <unordered_map>

namespace firevision::mission::assignment {
namespace {

[[nodiscard]] bool is_better_candidate(
    const AssignmentCandidateScore& a,
    const AssignmentCandidateScore& b) noexcept {
    if (a.suitability_score != b.suitability_score) {
        return a.suitability_score > b.suitability_score;
    }
    if (a.estimated_scba_margin_s != b.estimated_scba_margin_s) {
        return a.estimated_scba_margin_s > b.estimated_scba_margin_s;
    }
    return a.responder_id.value() < b.responder_id.value();
}

} // namespace

FirefighterAssignmentEngine::FirefighterAssignmentEngine(
    std::unique_ptr<IFirefighterAssignmentStrategy> strategy)
    : strategy_(strategy != nullptr ? std::move(strategy)
                                    : std::make_unique<RuleBasedAssignmentStrategy>()) {}

void FirefighterAssignmentEngine::set_strategy(
    std::unique_ptr<IFirefighterAssignmentStrategy> strategy) {
    if (strategy != nullptr) {
        strategy_ = std::move(strategy);
    }
}

const IFirefighterAssignmentStrategy& FirefighterAssignmentEngine::strategy() const noexcept {
    return *strategy_;
}

AssignmentOutcome FirefighterAssignmentEngine::assign_mission(
    const AssignmentRequest& request,
    const std::vector<ResponderProfile>& responders,
    const std::vector<sensors::RoomHazardAssessment>& hazards,
    time::Timestamp timestamp,
    std::uint64_t assignment_version,
    std::uint64_t assignment_id) const {
    AssignmentOutcome outcome{};
    outcome.mission_id = request.mission.mission_id;

    std::vector<AssignmentCandidateScore> eligible;
    eligible.reserve(responders.size());
    std::vector<const ResponderProfile*> eligible_profiles;
    eligible_profiles.reserve(responders.size());

    for (const auto& r : responders) {
        const AssignmentCandidateScore s = strategy_->evaluate_candidate(
            r,
            request.mission,
            request.target_position,
            request.estimated_route_cost_s,
            hazards);
        if (s.eligible) {
            eligible.push_back(s);
            eligible_profiles.push_back(&r);
        }
    }

    std::vector<std::size_t> order(eligible.size());
    for (std::size_t i = 0U; i < order.size(); ++i) {
        order[i] = i;
    }
    std::sort(order.begin(), order.end(), [&](std::size_t ia, std::size_t ib) {
        return is_better_candidate(eligible[ia], eligible[ib]);
    });

    auto make_failure = [&](const std::string& code, const std::string& msg) {
        outcome.assigned = false;
        outcome.failure_reason = msg;
        outcome.decision.decision_id = assignment_id;
        outcome.decision.confidence_score = 0.80;
        outcome.decision.evidence_list.push_back("responders_evaluated=" + std::to_string(responders.size()));
        outcome.decision.reason_codes.push_back(MissionReason{code, msg, "firefighter_assignment"});
        outcome.decision.decision_timestamp = timestamp;
        outcome.decision.decision_version = assignment_version;
        outcome.decision.decision_source = strategy_->strategy_name();
        return outcome;
    };

    if (order.empty()) {
        return make_failure("NO_ELIGIBLE_PRIMARY", "No eligible primary responder available");
    }

    const std::size_t primary_idx = order[0];
    const auto& primary_score = eligible[primary_idx];
    const auto* primary_prof = eligible_profiles[primary_idx];

    MissionAssignment asg{};
    asg.assignment_id = assignment_id;
    asg.mission_id = request.mission.mission_id;
    asg.primary_firefighter_id = primary_score.responder_id;
    asg.team_callsign = primary_prof->callsign;
    asg.assignment_version = assignment_version;
    asg.workload_score = primary_score.workload_score;
    asg.estimated_scba_margin_s = primary_score.estimated_scba_margin_s;

    double min_margin = primary_score.estimated_scba_margin_s;

    // Backup responder pairing (must be distinct from primary, and if RIT is required,
    // preserve at least one distinct rit_capable responder for RIT standby)
    std::size_t backup_idx = order.size();
    if (request.mission.constraints.requires_backup) {
        auto has_remaining_rit = [&](std::size_t chosen_backup_idx) {
            if (!request.mission.constraints.requires_rit) {
                return true;
            }
            for (std::size_t j = 1U; j < order.size(); ++j) {
                const std::size_t ridx = order[j];
                if (ridx == chosen_backup_idx) {
                    continue;
                }
                if (eligible[ridx].responder_id != primary_score.responder_id &&
                    eligible_profiles[ridx]->rit_capable) {
                    return true;
                }
            }
            return false;
        };

        for (std::size_t k = 1U; k < order.size(); ++k) {
            const std::size_t idx = order[k];
            if (eligible[idx].responder_id != primary_score.responder_id &&
                has_remaining_rit(idx)) {
                backup_idx = idx;
                asg.backup_firefighter_ids.push_back(eligible[idx].responder_id);
                min_margin = std::min(min_margin, eligible[idx].estimated_scba_margin_s);
                break;
            }
        }
        if (backup_idx == order.size()) {
            // Check if failure is due to no backup at all vs no remaining RIT
            if (order.size() >= 2U && request.mission.constraints.requires_rit) {
                return make_failure("NO_ELIGIBLE_RIT", "Mission requires RIT responder, none eligible");
            }
            return make_failure("NO_ELIGIBLE_BACKUP", "Mission requires backup responder, none eligible");
        }
    }

    // RIT standby assignment (must be distinct from primary & backup, and rit_capable)
    if (request.mission.constraints.requires_rit) {
        std::size_t rit_idx = order.size();
        for (std::size_t k = 1U; k < order.size(); ++k) {
            const std::size_t idx = order[k];
            if (idx == backup_idx) {
                continue;
            }
            if (eligible_profiles[idx]->rit_capable) {
                rit_idx = idx;
                break;
            }
        }
        if (rit_idx == order.size()) {
            return make_failure("NO_ELIGIBLE_RIT", "Mission requires RIT responder, none eligible");
        }
        asg.rit_firefighter_id = eligible[rit_idx].responder_id;
        min_margin = std::min(min_margin, eligible[rit_idx].estimated_scba_margin_s);
    }

    asg.estimated_scba_margin_s = min_margin;
    std::ostringstream rat;
    rat << "primary=" << asg.primary_firefighter_id.value()
        << ";backups=" << asg.backup_firefighter_ids.size()
        << ";rit=" << asg.rit_firefighter_id.value();
    asg.rationale = rat.str();

    outcome.assigned = true;
    outcome.assignment = std::move(asg);

    outcome.decision.decision_id = assignment_id;
    outcome.decision.confidence_score = primary_score.confidence_score;
    outcome.decision.evidence_list = primary_score.evidence;
    outcome.decision.reason_codes = primary_score.reasons;
    outcome.decision.decision_timestamp = timestamp;
    outcome.decision.decision_version = assignment_version;
    outcome.decision.decision_source = strategy_->strategy_name();

    return outcome;
}

AssignmentBatchResult FirefighterAssignmentEngine::assign_batch(
    const std::vector<AssignmentRequest>& requests,
    const std::vector<ResponderProfile>& responders,
    const std::vector<sensors::RoomHazardAssessment>& hazards,
    time::Timestamp timestamp,
    std::uint64_t assignment_version) const {
    AssignmentBatchResult batch{};
    batch.outcomes.reserve(requests.size());

    // Local copy of responders so active_mission_count increments atomically across the batch
    // for deterministic workload balancing without mutating the caller's input snapshot.
    std::vector<ResponderProfile> working_responders = responders;
    std::unordered_map<std::uint64_t, std::size_t> index_by_id;
    index_by_id.reserve(working_responders.size());
    for (std::size_t i = 0U; i < working_responders.size(); ++i) {
        index_by_id[working_responders[i].responder_id.value()] = i;
    }

    std::unordered_map<std::uint64_t, const sensors::RoomHazardAssessment*> hazard_by_room;
    hazard_by_room.reserve(hazards.size());
    for (const auto& h : hazards) {
        hazard_by_room[h.room_id.value()] = &h;
    }
    std::vector<sensors::RoomHazardAssessment> single_hazard;
    single_hazard.reserve(1U);

    double sum_workload = 0.0;
    double min_margin = std::numeric_limits<double>::max();
    std::uint64_t next_id = 1U;

    for (const auto& req : requests) {
        single_hazard.clear();
        if (const auto hit = hazard_by_room.find(req.mission.objective.target_room_id.value());
            hit != hazard_by_room.end()) {
            single_hazard.push_back(*hit->second);
        }
        AssignmentOutcome out = assign_mission(
            req,
            working_responders,
            single_hazard,
            timestamp,
            assignment_version,
            next_id++);

        if (out.assigned) {
            ++batch.assigned_count;
            sum_workload += out.assignment.workload_score;
            if (out.assignment.estimated_scba_margin_s < min_margin) {
                min_margin = out.assignment.estimated_scba_margin_s;
            }
            batch.assignments.push_back(out.assignment);

            // Increment active_mission_count for primary & backups in local batch state
            if (const auto it = index_by_id.find(out.assignment.primary_firefighter_id.value());
                it != index_by_id.end()) {
                ++working_responders[it->second].active_mission_count;
            }
            for (const auto bid : out.assignment.backup_firefighter_ids) {
                if (const auto it = index_by_id.find(bid.value()); it != index_by_id.end()) {
                    ++working_responders[it->second].active_mission_count;
                }
            }
        } else {
            ++batch.unassigned_count;
        }

        batch.decisions.push_back(out.decision);
        batch.outcomes.push_back(std::move(out));
    }

    if (batch.assigned_count > 0U) {
        batch.average_workload_score = sum_workload / static_cast<double>(batch.assigned_count);
        batch.min_scba_margin_s = min_margin;
    }

    return batch;
}

} // namespace firevision::mission::assignment
