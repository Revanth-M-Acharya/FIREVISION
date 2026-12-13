#include "firevision/mission/lifecycle/mission_lifecycle_manager.hpp"

#include <algorithm>

namespace firevision::mission::lifecycle {
namespace {

[[nodiscard]] MissionEventKind event_kind_for_transition(
    MissionStatus to_status) noexcept {
    switch (to_status) {
        case MissionStatus::Created:
        case MissionStatus::Queued:
            return MissionEventKind::MissionCreation;
        case MissionStatus::Assigned:
            return MissionEventKind::MissionAssignment;
        case MissionStatus::Accepted:
            return MissionEventKind::MissionAcceptance;
        case MissionStatus::Executing:
        case MissionStatus::Waiting:
        case MissionStatus::Paused:
        case MissionStatus::Blocked:
            return MissionEventKind::ExecutionUpdate;
        case MissionStatus::Replanned:
            return MissionEventKind::MissionReplanning;
        case MissionStatus::Completed:
            return MissionEventKind::MissionCompletion;
        case MissionStatus::Failed:
        case MissionStatus::TimedOut:
            return MissionEventKind::MissionFailure;
        case MissionStatus::Cancelled:
            return MissionEventKind::MissionCancellation;
    }
    return MissionEventKind::ExecutionUpdate;
}

[[nodiscard]] MissionDecision make_transition_decision(
    std::uint64_t decision_id,
    bool accepted,
    MissionID mid,
    MissionStatus from_status,
    MissionStatus to_status,
    const std::string& reason,
    time::Timestamp ts,
    std::uint64_t version) {
    MissionDecision d{};
    d.decision_id = decision_id;
    d.confidence_score = accepted ? 1.0 : 0.0;
    d.evidence_list.push_back(
        "mission_id=" + std::to_string(mid.value()) +
        ";from=" + to_string(from_status) +
        ";to=" + to_string(to_status));
    d.reason_codes.push_back(MissionReason{
        accepted ? "LIFECYCLE_TRANSITION_ACCEPTED" : "LIFECYCLE_TRANSITION_REJECTED",
        reason.empty() ? std::string("Lifecycle transition") : reason,
        "mission_lifecycle"});
    d.decision_timestamp = ts;
    d.decision_version = version;
    d.decision_source = "MissionLifecycleManager";
    return d;
}

} // namespace

bool MissionLifecycleManager::is_valid_transition(
    MissionStatus from,
    MissionStatus to) noexcept {
    if (is_terminal_status(from) || from == to) {
        return false;
    }

    switch (from) {
        case MissionStatus::Created:
            return to == MissionStatus::Queued || to == MissionStatus::Assigned ||
                   to == MissionStatus::Replanned || to == MissionStatus::Cancelled ||
                   to == MissionStatus::Failed || to == MissionStatus::TimedOut;
        case MissionStatus::Queued:
            return to == MissionStatus::Assigned || to == MissionStatus::Waiting ||
                   to == MissionStatus::Blocked || to == MissionStatus::Replanned ||
                   to == MissionStatus::Cancelled || to == MissionStatus::Failed ||
                   to == MissionStatus::TimedOut;
        case MissionStatus::Assigned:
            return to == MissionStatus::Accepted || to == MissionStatus::Executing ||
                   to == MissionStatus::Waiting || to == MissionStatus::Paused ||
                   to == MissionStatus::Blocked || to == MissionStatus::Replanned ||
                   to == MissionStatus::Cancelled || to == MissionStatus::Failed ||
                   to == MissionStatus::TimedOut;
        case MissionStatus::Accepted:
            return to == MissionStatus::Executing || to == MissionStatus::Waiting ||
                   to == MissionStatus::Paused || to == MissionStatus::Blocked ||
                   to == MissionStatus::Replanned || to == MissionStatus::Cancelled ||
                   to == MissionStatus::Failed || to == MissionStatus::TimedOut;
        case MissionStatus::Executing:
            return to == MissionStatus::Waiting || to == MissionStatus::Paused ||
                   to == MissionStatus::Blocked || to == MissionStatus::Replanned ||
                   to == MissionStatus::Completed || to == MissionStatus::Cancelled ||
                   to == MissionStatus::Failed || to == MissionStatus::TimedOut;
        case MissionStatus::Waiting:
            return to == MissionStatus::Assigned || to == MissionStatus::Executing ||
                   to == MissionStatus::Paused || to == MissionStatus::Blocked ||
                   to == MissionStatus::Replanned || to == MissionStatus::Cancelled ||
                   to == MissionStatus::Failed || to == MissionStatus::TimedOut;
        case MissionStatus::Paused:
            return to == MissionStatus::Executing || to == MissionStatus::Waiting ||
                   to == MissionStatus::Blocked || to == MissionStatus::Replanned ||
                   to == MissionStatus::Cancelled || to == MissionStatus::Failed ||
                   to == MissionStatus::TimedOut;
        case MissionStatus::Blocked:
            return to == MissionStatus::Queued || to == MissionStatus::Assigned ||
                   to == MissionStatus::Executing || to == MissionStatus::Replanned ||
                   to == MissionStatus::Cancelled || to == MissionStatus::Failed ||
                   to == MissionStatus::TimedOut;
        case MissionStatus::Replanned:
            return to == MissionStatus::Queued || to == MissionStatus::Assigned ||
                   to == MissionStatus::Accepted || to == MissionStatus::Executing ||
                   to == MissionStatus::Cancelled || to == MissionStatus::Failed ||
                   to == MissionStatus::TimedOut;
        case MissionStatus::Completed:
        case MissionStatus::Cancelled:
        case MissionStatus::Failed:
        case MissionStatus::TimedOut:
            return false;
    }
    return false;
}

void MissionLifecycleManager::set_replay_mode(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    replay_mode_ = enabled;
}

bool MissionLifecycleManager::is_replay_mode() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return replay_mode_;
}

bool MissionLifecycleManager::register_mission(
    const MissionState& mission,
    time::Timestamp timestamp,
    std::uint64_t tick,
    const std::string& actor) {
    if (!mission.mission_id.is_valid()) {
        return false;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (replay_mode_) {
        return false;
    }
    if (missions_.find(mission.mission_id.value()) != missions_.end()) {
        return false;
    }

    ManagedMission mm{};
    mm.mission = mission;
    mm.exec.mission_id = mission.mission_id;
    mm.exec.status = mission.status;
    mm.exec.started_at = timestamp;
    mm.exec.last_tick_at = timestamp;

    MissionTimelineEntry entry{};
    entry.sequence_number = next_seq_++;
    entry.event_kind = MissionEventKind::MissionCreation;
    entry.mission_id = mission.mission_id;
    entry.from_status = MissionStatus::Created;
    entry.to_status = mission.status;
    entry.timestamp = timestamp;
    entry.simulation_tick = tick;
    entry.reason = "Mission registered in lifecycle manager";
    entry.actor = actor;

    mm.history.mission_id = mission.mission_id;
    mm.history.entries.push_back(entry);
    global_timeline_.push_back(entry);

    missions_.emplace(mission.mission_id.value(), std::move(mm));
    return true;
}

LifecycleTransitionResult MissionLifecycleManager::transition(
    MissionID mission_id,
    MissionStatus to_status,
    time::Timestamp timestamp,
    std::uint64_t tick,
    const std::string& reason,
    const std::string& actor) {
    std::lock_guard<std::mutex> lock(mutex_);
    LifecycleTransitionResult res{};
    res.mission_id = mission_id;
    res.to_status = to_status;

    if (replay_mode_) {
        res.rejection_reason = "ReplayMode active: lifecycle mutations locked";
        res.decision = make_transition_decision(
            next_decision_id_++,
            false,
            mission_id,
            MissionStatus::Created,
            to_status,
            res.rejection_reason,
            timestamp,
            0U);
        return res;
    }

    const auto it = missions_.find(mission_id.value());
    if (it == missions_.end()) {
        res.rejection_reason = "Unknown mission_id";
        res.decision = make_transition_decision(
            next_decision_id_++,
            false,
            mission_id,
            MissionStatus::Created,
            to_status,
            res.rejection_reason,
            timestamp,
            0U);
        return res;
    }

    ManagedMission& mm = it->second;
    res.from_status = mm.exec.status;

    if (timestamp.nanoseconds() < mm.exec.last_tick_at.nanoseconds()) {
        res.rejection_reason = "Non-monotonic timestamp rejected";
        res.decision = make_transition_decision(
            next_decision_id_++,
            false,
            mission_id,
            mm.exec.status,
            to_status,
            res.rejection_reason,
            timestamp,
            mm.mission.version);
        return res;
    }

    if (!is_valid_transition(mm.exec.status, to_status)) {
        res.rejection_reason = std::string("Invalid FSM transition from ") +
                               to_string(mm.exec.status) + " to " + to_string(to_status);
        res.decision = make_transition_decision(
            next_decision_id_++,
            false,
            mission_id,
            mm.exec.status,
            to_status,
            res.rejection_reason,
            timestamp,
            mm.mission.version);
        return res;
    }

    const MissionStatus old_status = mm.exec.status;
    mm.exec.status = to_status;
    mm.exec.last_tick_at = timestamp;
    if (to_status == MissionStatus::Blocked) {
        mm.exec.blocked_reason = reason;
    } else if (to_status == MissionStatus::Executing) {
        mm.exec.blocked_reason.clear();
    }
    if (to_status == MissionStatus::Replanned) {
        ++mm.exec.retry_count;
    }
    mm.mission.status = to_status;
    mm.mission.metadata.updated_at = timestamp;
    ++mm.mission.version;

    MissionTimelineEntry entry{};
    entry.sequence_number = next_seq_++;
    entry.event_kind = event_kind_for_transition(to_status);
    entry.mission_id = mission_id;
    entry.from_status = old_status;
    entry.to_status = to_status;
    entry.timestamp = timestamp;
    entry.simulation_tick = tick;
    entry.reason = reason;
    entry.actor = actor;

    mm.history.entries.push_back(entry);
    global_timeline_.push_back(entry);

    res.accepted = true;
    res.timeline_entry = entry;
    res.decision = make_transition_decision(
        next_decision_id_++,
        true,
        mission_id,
        old_status,
        to_status,
        reason,
        timestamp,
        mm.mission.version);
    return res;
}

bool MissionLifecycleManager::update_progress(
    MissionID mission_id,
    const MissionProgress& progress,
    time::Timestamp timestamp,
    std::uint64_t tick) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (replay_mode_) {
        return false;
    }
    const auto it = missions_.find(mission_id.value());
    if (it == missions_.end()) {
        return false;
    }
    ManagedMission& mm = it->second;
    if (is_terminal_status(mm.exec.status) ||
        timestamp.nanoseconds() < mm.exec.last_tick_at.nanoseconds()) {
        return false;
    }

    mm.mission.progress = progress;
    mm.mission.progress.completion_ratio = std::clamp(progress.completion_ratio, 0.0, 1.0);
    mm.exec.last_tick_at = timestamp;
    mm.mission.metadata.updated_at = timestamp;

    MissionCheckpoint cp{};
    cp.checkpoint_id = static_cast<std::uint64_t>(mm.history.checkpoints.size()) + 1U;
    cp.mission_id = mission_id;
    cp.label = "progress_update";
    cp.tick_index = tick;
    cp.timestamp = timestamp;
    cp.progress_ratio = mm.mission.progress.completion_ratio;
    cp.status = mm.exec.status;
    mm.history.checkpoints.push_back(std::move(cp));
    return true;
}

std::vector<LifecycleTransitionResult> MissionLifecycleManager::check_timeouts(
    time::Timestamp now,
    std::uint64_t tick) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<LifecycleTransitionResult> timed_out;
    if (replay_mode_) {
        return timed_out;
    }

    std::vector<MissionID> candidates;
    for (const auto& kv : missions_) {
        const auto& mm = kv.second;
        if (is_terminal_status(mm.exec.status)) {
            continue;
        }
        const auto deadline_ns = mm.mission.constraints.deadline.nanoseconds();
        if (deadline_ns > 0ULL &&
            now.nanoseconds() > deadline_ns &&
            now.nanoseconds() >= mm.exec.last_tick_at.nanoseconds()) {
            candidates.push_back(mm.mission.mission_id);
        }
    }
    std::sort(candidates.begin(), candidates.end(), [](MissionID a, MissionID b) {
        return a.value() < b.value();
    });

    for (const MissionID mid : candidates) {
        auto& mm = missions_.at(mid.value());
        const MissionStatus old_status = mm.exec.status;
        mm.exec.status = MissionStatus::TimedOut;
        mm.exec.last_tick_at = now;
        mm.mission.status = MissionStatus::TimedOut;
        mm.mission.metadata.updated_at = now;
        ++mm.mission.version;

        MissionTimelineEntry entry{};
        entry.sequence_number = next_seq_++;
        entry.event_kind = MissionEventKind::MissionFailure;
        entry.mission_id = mid;
        entry.from_status = old_status;
        entry.to_status = MissionStatus::TimedOut;
        entry.timestamp = now;
        entry.simulation_tick = tick;
        entry.reason = "Mission deadline exceeded";
        entry.actor = "MissionLifecycleManager";

        mm.history.entries.push_back(entry);
        global_timeline_.push_back(entry);

        LifecycleTransitionResult res{};
        res.accepted = true;
        res.mission_id = mid;
        res.from_status = old_status;
        res.to_status = MissionStatus::TimedOut;
        res.timeline_entry = entry;
        res.decision = make_transition_decision(
            next_decision_id_++,
            true,
            mid,
            old_status,
            MissionStatus::TimedOut,
            entry.reason,
            now,
            mm.mission.version);
        timed_out.push_back(std::move(res));
    }

    return timed_out;
}

std::optional<MissionExecutionState> MissionLifecycleManager::execution_state(
    MissionID mission_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = missions_.find(mission_id.value());
    if (it == missions_.end()) {
        return std::nullopt;
    }
    return it->second.exec;
}

std::optional<MissionHistory> MissionLifecycleManager::history(MissionID mission_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = missions_.find(mission_id.value());
    if (it == missions_.end()) {
        return std::nullopt;
    }
    return it->second.history;
}

std::vector<MissionTimelineEntry> MissionLifecycleManager::all_timeline_entries() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return global_timeline_;
}

std::size_t MissionLifecycleManager::active_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::size_t count = 0U;
    for (const auto& kv : missions_) {
        if (!is_terminal_status(kv.second.exec.status)) {
            ++count;
        }
    }
    return count;
}

std::size_t MissionLifecycleManager::total_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return missions_.size();
}

} // namespace firevision::mission::lifecycle
