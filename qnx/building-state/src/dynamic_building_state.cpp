#include "firevision/building_state/dynamic_building_state.hpp"

#include <cmath>

#include "binary_codec_helpers.hpp"

namespace firevision::building_state {

namespace {

inline constexpr std::uint32_t kEventDynamicStateChanged = 2201U;

bool is_valid_confidence(double c) noexcept {
    return std::isfinite(c) && c >= 0.0 && c <= 1.0;
}

bool is_finite_point3d(const geometry::Point3D& pt) noexcept {
    return std::isfinite(pt.x) && std::isfinite(pt.y) && std::isfinite(pt.z);
}

bool has_door(const StaticBuildingModel& m, DoorId id) {
    for (const auto& d : m.infrastructure.doors) {
        if (d.id == id) {
            return true;
        }
    }
    return false;
}

bool has_elevator(const StaticBuildingModel& m, domain::ids::ElevatorId id) {
    for (const auto& e : m.infrastructure.elevators) {
        if (e.id == id) {
            return true;
        }
    }
    return false;
}

bool has_stair(const StaticBuildingModel& m, domain::ids::StairId id) {
    for (const auto& s : m.infrastructure.staircases) {
        if (s.id == id) {
            return true;
        }
    }
    return false;
}

bool has_exit(const StaticBuildingModel& m, domain::ids::ExitId id) {
    for (const auto& ex : m.infrastructure.exits) {
        if (ex.id == id) {
            return true;
        }
    }
    return false;
}

bool has_floor(const StaticBuildingModel& m, domain::ids::FloorId id) {
    for (const auto& f : m.floors.floors) {
        if (f.id == id) {
            return true;
        }
    }
    return false;
}

bool has_zone(const StaticBuildingModel& m, domain::ids::ZoneId id) {
    for (const auto& z : m.zones.zones) {
        if (z.id == id) {
            return true;
        }
    }
    return false;
}

void mark_stale_if_expired(DynamicObservationMeta& meta,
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

void serialize_meta(std::vector<std::uint8_t>& out, const DynamicObservationMeta& meta, bool& ok) {
    if (!detail::append_bounded_string(out, meta.source_id, kMaxDynamicStringBytes)) {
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

bool deserialize_meta(const std::vector<std::uint8_t>& data,
                      std::size_t& offset,
                      DynamicObservationMeta& meta) {
    std::uint8_t prov = 0U;
    std::uint8_t ep = 0U;
    std::uint64_t ev_ns = 0U;
    std::uint8_t ev_dom = 0U;
    std::uint64_t rx_ns = 0U;
    std::uint8_t rx_dom = 0U;
    if (!detail::read_bounded_string(data, offset, meta.source_id, kMaxDynamicStringBytes) ||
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

template <typename MapType, typename KeyType, typename ValueType, typename StatusFieldFn>
core::Status apply_tracked_update(MapType& store,
                                  const KeyType& key,
                                  ValueType incoming,
                                  StatusFieldFn get_status) {
    if (store.size() >= kMaxDynamicEntities && store.find(key) == store.end()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Dynamic entity capacity exceeded");
    }
    auto it = store.find(key);
    if (it != store.end()) {
        const auto& prev = it->second;
        if (incoming.meta.event_time < prev.meta.event_time) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Stale out-of-order event_time rejected");
        }
        // Detect conflict between two distinct fresh sources reporting different values at similar times.
        if (incoming.meta.source_id != prev.meta.source_id &&
            get_status(incoming) != get_status(prev) &&
            prev.meta.epistemic != EpistemicLabel::Stale &&
            prev.meta.epistemic != EpistemicLabel::Unknown &&
            incoming.meta.epistemic != EpistemicLabel::Unknown) {
            incoming.meta.epistemic = EpistemicLabel::Conflicting;
        }
    }
    store[key] = std::move(incoming);
    return core::Status::success();
}

} // namespace

DynamicBuildingStateSnapshot::DynamicBuildingStateSnapshot(const DynamicBuildingStateSnapshot& other)
    : building_id(other.building_id), version(other.version), captured_at(other.captured_at) {
    detail::copy_vector_bounded(doors, other.doors);
    detail::copy_vector_bounded(elevators, other.elevators);
    detail::copy_vector_bounded(stairs, other.stairs);
    detail::copy_vector_bounded(exits, other.exits);
    detail::copy_vector_bounded(occupants, other.occupants);
    detail::copy_vector_bounded(firefighters, other.firefighters);
    detail::copy_vector_bounded(commanders, other.commanders);
}

DynamicBuildingStateSnapshot& DynamicBuildingStateSnapshot::operator=(
    const DynamicBuildingStateSnapshot& other) {
    if (this == &other) {
        return *this;
    }
    DynamicBuildingStateSnapshot copy(other);
    *this = std::move(copy);
    return *this;
}

DynamicBuildingStateTracker::DynamicBuildingStateTracker(
    const StaticBuildingDigitalModel& static_model,
    time::Duration freshness_limit,
    events::EventDispatcher* dispatcher)
    : static_model_(static_model),
      freshness_limit_(freshness_limit),
      dispatcher_(dispatcher) {
    // Initialize static infrastructure items explicitly as Unknown (never silently safe).
    for (const auto& d : static_model_.model().infrastructure.doors) {
        doors_[d.id] = DoorDynamicState{d.id, DoorDynamicStatus::Unknown, {}};
    }
    for (const auto& e : static_model_.model().infrastructure.elevators) {
        elevators_[e.id] = ElevatorDynamicState{
            e.id, ElevatorDynamicStatus::Unknown, domain::ids::FloorId(0U), {}};
    }
    for (const auto& s : static_model_.model().infrastructure.staircases) {
        stairs_[s.id] = StairDynamicState{s.id, PassageStatus::Unknown, {}};
    }
    for (const auto& ex : static_model_.model().infrastructure.exits) {
        exits_[ex.id] = ExitDynamicState{ex.id, PassageStatus::Unknown, {}};
    }
}

core::Status DynamicBuildingStateTracker::validate_meta(
    const DynamicObservationMeta& meta) const {
    if (meta.source_id.empty() || meta.source_id.size() > kMaxDynamicStringBytes) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "DynamicObservationMeta source_id invalid");
    }
    if (meta.provenance == ProvenanceKind::Unspecified) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "DynamicObservationMeta provenance unspecified");
    }
    if (!is_valid_confidence(meta.confidence)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Confidence must be in [0.0, 1.0]");
    }
    return core::Status::success();
}

void DynamicBuildingStateTracker::record_change(const std::string& kind,
                                                std::uint64_t entity_id,
                                                EpistemicLabel epistemic,
                                                const time::Timestamp& at) {
    ++version_;
    ++event_sequence_;
    if (history_.size() >= kMaxDynamicHistoryEntries) {
        history_.pop_front();
    }
    history_.push_back(DynamicStateChangeRecord{
        event_sequence_, version_, kind, entity_id, epistemic, at});

    if (dispatcher_ != nullptr) {
        events::Event ev;
        ev.type = events::EventType{kEventDynamicStateChanged, "DynamicStateChanged." + kind};
        ev.sequence_id = event_sequence_;
        ev.timestamp = at;
        ev.source_component = "DynamicBuildingStateTracker";
        (void)dispatcher_->publish(ev);
    }
}

core::Status DynamicBuildingStateTracker::update_door(const DoorDynamicState& update) {
    if (!update.door_id.is_valid() || !has_door(static_model_.model(), update.door_id)) {
        return core::Status::failure(core::ErrorCode::NotFound, "Unknown static DoorId");
    }
    const core::Status meta_ok = validate_meta(update.meta);
    if (!meta_ok.ok()) {
        return meta_ok;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status st = apply_tracked_update(
        doors_, update.door_id, update, [](const DoorDynamicState& d) { return d.status; });
    if (!st.ok()) {
        return st;
    }
    record_change("Door", update.door_id.value(), doors_[update.door_id].meta.epistemic,
                  update.meta.receive_time);
    return core::Status::success();
}

core::Status DynamicBuildingStateTracker::update_elevator(const ElevatorDynamicState& update) {
    if (!update.elevator_id.is_valid() ||
        !has_elevator(static_model_.model(), update.elevator_id)) {
        return core::Status::failure(core::ErrorCode::NotFound, "Unknown static ElevatorId");
    }
    if (update.current_floor_id.is_valid() &&
        !has_floor(static_model_.model(), update.current_floor_id)) {
        return core::Status::failure(core::ErrorCode::NotFound,
                                     "Unknown FloorId on ElevatorDynamicState");
    }
    const core::Status meta_ok = validate_meta(update.meta);
    if (!meta_ok.ok()) {
        return meta_ok;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status st = apply_tracked_update(
        elevators_, update.elevator_id, update,
        [](const ElevatorDynamicState& e) { return e.status; });
    if (!st.ok()) {
        return st;
    }
    record_change("Elevator", update.elevator_id.value(),
                  elevators_[update.elevator_id].meta.epistemic, update.meta.receive_time);
    return core::Status::success();
}

core::Status DynamicBuildingStateTracker::update_stair(const StairDynamicState& update) {
    if (!update.stair_id.is_valid() || !has_stair(static_model_.model(), update.stair_id)) {
        return core::Status::failure(core::ErrorCode::NotFound, "Unknown static StairId");
    }
    const core::Status meta_ok = validate_meta(update.meta);
    if (!meta_ok.ok()) {
        return meta_ok;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status st = apply_tracked_update(
        stairs_, update.stair_id, update,
        [](const StairDynamicState& s) { return s.accessibility; });
    if (!st.ok()) {
        return st;
    }
    record_change("Staircase", update.stair_id.value(),
                  stairs_[update.stair_id].meta.epistemic, update.meta.receive_time);
    return core::Status::success();
}

core::Status DynamicBuildingStateTracker::update_exit(const ExitDynamicState& update) {
    if (!update.exit_id.is_valid() || !has_exit(static_model_.model(), update.exit_id)) {
        return core::Status::failure(core::ErrorCode::NotFound, "Unknown static ExitId");
    }
    const core::Status meta_ok = validate_meta(update.meta);
    if (!meta_ok.ok()) {
        return meta_ok;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status st = apply_tracked_update(
        exits_, update.exit_id, update, [](const ExitDynamicState& ex) { return ex.availability; });
    if (!st.ok()) {
        return st;
    }
    record_change("Exit", update.exit_id.value(), exits_[update.exit_id].meta.epistemic,
                  update.meta.receive_time);
    return core::Status::success();
}

core::Status DynamicBuildingStateTracker::update_occupant(const OccupantDynamicState& update) {
    if (!update.occupant_id.is_valid() ||
        !has_floor(static_model_.model(), update.floor_id) ||
        (update.zone_id.is_valid() && !has_zone(static_model_.model(), update.zone_id)) ||
        !is_finite_point3d(update.position) || update.estimated_count == 0U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid OccupantDynamicState fields or static reference");
    }
    const core::Status meta_ok = validate_meta(update.meta);
    if (!meta_ok.ok()) {
        return meta_ok;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status st = apply_tracked_update(
        occupants_, update.occupant_id, update,
        [](const OccupantDynamicState& o) { return o.zone_id.value(); });
    if (!st.ok()) {
        return st;
    }
    record_change("Occupant", update.occupant_id.value(),
                  occupants_[update.occupant_id].meta.epistemic, update.meta.receive_time);
    return core::Status::success();
}

core::Status DynamicBuildingStateTracker::update_firefighter(
    const FirefighterDynamicState& update) {
    if (!update.firefighter_id.is_valid() ||
        !has_floor(static_model_.model(), update.floor_id) ||
        (update.zone_id.is_valid() && !has_zone(static_model_.model(), update.zone_id)) ||
        !is_finite_point3d(update.position) ||
        update.callsign.empty() || update.callsign.size() > kMaxDynamicStringBytes) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid FirefighterDynamicState fields or static reference");
    }
    const core::Status meta_ok = validate_meta(update.meta);
    if (!meta_ok.ok()) {
        return meta_ok;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status st = apply_tracked_update(
        firefighters_, update.firefighter_id, update,
        [](const FirefighterDynamicState& f) { return f.duty_status; });
    if (!st.ok()) {
        return st;
    }
    record_change("Firefighter", update.firefighter_id.value(),
                  firefighters_[update.firefighter_id].meta.epistemic, update.meta.receive_time);
    return core::Status::success();
}

core::Status DynamicBuildingStateTracker::update_commander(const CommanderDynamicState& update) {
    if (!update.commander_id.is_valid() || update.callsign.empty() ||
        update.callsign.size() > kMaxDynamicStringBytes || update.role.empty() ||
        update.role.size() > kMaxDynamicStringBytes) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid CommanderDynamicState fields");
    }
    const core::Status meta_ok = validate_meta(update.meta);
    if (!meta_ok.ok()) {
        return meta_ok;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status st = apply_tracked_update(
        commanders_, update.commander_id, update,
        [](const CommanderDynamicState& c) { return c.on_scene; });
    if (!st.ok()) {
        return st;
    }
    record_change("Commander", update.commander_id.value(),
                  commanders_[update.commander_id].meta.epistemic, update.meta.receive_time);
    return core::Status::success();
}

void DynamicBuildingStateTracker::mark_stale_entries(const time::Timestamp& now) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& [id, d] : doors_) {
        mark_stale_if_expired(d.meta, now, freshness_limit_);
    }
    for (auto& [id, e] : elevators_) {
        mark_stale_if_expired(e.meta, now, freshness_limit_);
    }
    for (auto& [id, s] : stairs_) {
        mark_stale_if_expired(s.meta, now, freshness_limit_);
    }
    for (auto& [id, ex] : exits_) {
        mark_stale_if_expired(ex.meta, now, freshness_limit_);
    }
    for (auto& [id, o] : occupants_) {
        mark_stale_if_expired(o.meta, now, freshness_limit_);
    }
    for (auto& [id, f] : firefighters_) {
        mark_stale_if_expired(f.meta, now, freshness_limit_);
    }
    for (auto& [id, c] : commanders_) {
        mark_stale_if_expired(c.meta, now, freshness_limit_);
    }
}

core::Status DynamicBuildingStateTracker::restore_snapshot(
    const DynamicBuildingStateSnapshot& snapshot) {
    const DynamicBuildingStateValidator val(&static_model_);
    const auto rep = val.validate(
        snapshot, validation::ValidationContext{"Restore", "DynamicBuildingStateSnapshot"});
    if (!rep.is_valid()) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "Dynamic snapshot validation failed on restore");
    }

    std::lock_guard<std::mutex> lock(mutex_);
    doors_.clear();
    elevators_.clear();
    stairs_.clear();
    exits_.clear();
    occupants_.clear();
    firefighters_.clear();
    commanders_.clear();

    for (const auto& d : snapshot.doors) {
        doors_[d.door_id] = d;
    }
    for (const auto& e : snapshot.elevators) {
        elevators_[e.elevator_id] = e;
    }
    for (const auto& s : snapshot.stairs) {
        stairs_[s.stair_id] = s;
    }
    for (const auto& ex : snapshot.exits) {
        exits_[ex.exit_id] = ex;
    }
    for (const auto& o : snapshot.occupants) {
        occupants_[o.occupant_id] = o;
    }
    for (const auto& f : snapshot.firefighters) {
        firefighters_[f.firefighter_id] = f;
    }
    for (const auto& c : snapshot.commanders) {
        commanders_[c.commander_id] = c;
    }
    version_ = snapshot.version;
    return core::Status::success();
}

DynamicBuildingStateSnapshot DynamicBuildingStateTracker::snapshot(
    const time::Timestamp& now) const {
    std::lock_guard<std::mutex> lock(mutex_);
    DynamicBuildingStateSnapshot snap;
    snap.building_id = static_model_.model().identity.id;
    snap.version = version_;
    snap.captured_at = now;

    for (const auto& [id, d] : doors_) {
        DoorDynamicState copy = d;
        mark_stale_if_expired(copy.meta, now, freshness_limit_);
        snap.doors.push_back(std::move(copy));
    }
    for (const auto& [id, e] : elevators_) {
        ElevatorDynamicState copy = e;
        mark_stale_if_expired(copy.meta, now, freshness_limit_);
        snap.elevators.push_back(std::move(copy));
    }
    for (const auto& [id, s] : stairs_) {
        StairDynamicState copy = s;
        mark_stale_if_expired(copy.meta, now, freshness_limit_);
        snap.stairs.push_back(std::move(copy));
    }
    for (const auto& [id, ex] : exits_) {
        ExitDynamicState copy = ex;
        mark_stale_if_expired(copy.meta, now, freshness_limit_);
        snap.exits.push_back(std::move(copy));
    }
    for (const auto& [id, o] : occupants_) {
        OccupantDynamicState copy = o;
        mark_stale_if_expired(copy.meta, now, freshness_limit_);
        snap.occupants.push_back(std::move(copy));
    }
    for (const auto& [id, f] : firefighters_) {
        FirefighterDynamicState copy = f;
        mark_stale_if_expired(copy.meta, now, freshness_limit_);
        snap.firefighters.push_back(std::move(copy));
    }
    for (const auto& [id, c] : commanders_) {
        CommanderDynamicState copy = c;
        mark_stale_if_expired(copy.meta, now, freshness_limit_);
        snap.commanders.push_back(std::move(copy));
    }

    return snap;
}

std::vector<DynamicStateChangeRecord> DynamicBuildingStateTracker::recent_history() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return {history_.begin(), history_.end()};
}

std::uint64_t DynamicBuildingStateTracker::current_version() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return version_;
}

std::optional<DoorDynamicState> DynamicBuildingStateTracker::find_door(DoorId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = doors_.find(id);
    return (it != doors_.end()) ? std::optional<DoorDynamicState>(it->second) : std::nullopt;
}

std::optional<ElevatorDynamicState> DynamicBuildingStateTracker::find_elevator(
    domain::ids::ElevatorId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = elevators_.find(id);
    return (it != elevators_.end()) ? std::optional<ElevatorDynamicState>(it->second) : std::nullopt;
}

std::optional<StairDynamicState> DynamicBuildingStateTracker::find_stair(
    domain::ids::StairId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = stairs_.find(id);
    return (it != stairs_.end()) ? std::optional<StairDynamicState>(it->second) : std::nullopt;
}

std::optional<ExitDynamicState> DynamicBuildingStateTracker::find_exit(
    domain::ids::ExitId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = exits_.find(id);
    return (it != exits_.end()) ? std::optional<ExitDynamicState>(it->second) : std::nullopt;
}

std::optional<OccupantDynamicState> DynamicBuildingStateTracker::find_occupant(
    domain::ids::OccupantId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = occupants_.find(id);
    return (it != occupants_.end()) ? std::optional<OccupantDynamicState>(it->second) : std::nullopt;
}

std::optional<FirefighterDynamicState> DynamicBuildingStateTracker::find_firefighter(
    domain::ids::FirefighterId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = firefighters_.find(id);
    return (it != firefighters_.end()) ? std::optional<FirefighterDynamicState>(it->second) : std::nullopt;
}

std::optional<CommanderDynamicState> DynamicBuildingStateTracker::find_commander(
    domain::ids::CommanderId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = commanders_.find(id);
    return (it != commanders_.end()) ? std::optional<CommanderDynamicState>(it->second) : std::nullopt;
}

DynamicBuildingStateValidator::DynamicBuildingStateValidator(
    const StaticBuildingDigitalModel* static_model) noexcept
    : static_model_(static_model) {}

void DynamicBuildingStateValidator::add_rule(
    const validation::ValidationRule<DynamicBuildingStateSnapshot>& rule) {
    custom_rules_.push_back(&rule);
}

validation::ValidationReport DynamicBuildingStateValidator::validate(
    const DynamicBuildingStateSnapshot& subject,
    const validation::ValidationContext& context) const {
    validation::ValidationReport report;

    report.add(validation::ValidationResult{
        subject.building_id.is_valid(), "BuildingIdValid",
        subject.building_id.is_valid() ? "ok" : "Dynamic snapshot building_id invalid"});

    for (std::size_t i = 0U; i < subject.doors.size(); ++i) {
        const auto& d = subject.doors[i];
        const bool ok = d.door_id.is_valid() && is_valid_confidence(d.meta.confidence) &&
                        (static_model_ == nullptr || has_door(static_model_->model(), d.door_id));
        report.add(validation::ValidationResult{
            ok, "DoorDynamicValid[" + std::to_string(i) + "]",
            ok ? "ok" : "Invalid DoorDynamicState"});
    }

    for (std::size_t i = 0U; i < subject.exits.size(); ++i) {
        const auto& ex = subject.exits[i];
        const bool ok = ex.exit_id.is_valid() && is_valid_confidence(ex.meta.confidence) &&
                        (static_model_ == nullptr || has_exit(static_model_->model(), ex.exit_id));
        report.add(validation::ValidationResult{
            ok, "ExitDynamicValid[" + std::to_string(i) + "]",
            ok ? "ok" : "Invalid ExitDynamicState"});
    }

    for (std::size_t i = 0U; i < subject.occupants.size(); ++i) {
        const auto& o = subject.occupants[i];
        const bool ok = o.occupant_id.is_valid() && is_finite_point3d(o.position) &&
                        is_valid_confidence(o.meta.confidence) &&
                        (static_model_ == nullptr || has_floor(static_model_->model(), o.floor_id));
        report.add(validation::ValidationResult{
            ok, "OccupantDynamicValid[" + std::to_string(i) + "]",
            ok ? "ok" : "Invalid OccupantDynamicState"});
    }

    for (const auto* rule : custom_rules_) {
        if (rule != nullptr) {
            report.add(rule->evaluate(subject, context));
        }
    }
    return report;
}

std::vector<std::uint8_t> DynamicBuildingStateSerializer::serialize_bytes(
    const serialization::Serializable& obj) const {
    const auto* snap = dynamic_cast<const DynamicBuildingStateSnapshot*>(&obj);
    if (snap == nullptr || snap->doors.size() > kMaxDynamicEntities ||
        snap->elevators.size() > kMaxDynamicEntities ||
        snap->stairs.size() > kMaxDynamicEntities ||
        snap->exits.size() > kMaxDynamicEntities ||
        snap->occupants.size() > kMaxDynamicEntities ||
        snap->firefighters.size() > kMaxDynamicEntities ||
        snap->commanders.size() > kMaxDynamicEntities) {
        return {};
    }

    std::vector<std::uint8_t> out;
    out.reserve(512U);
    bool ok = true;

    detail::append_pod(out, kDynamicStateMagic);
    const auto ver = snap->schema_version();
    detail::append_pod(out, ver.major);
    detail::append_pod(out, ver.minor);
    detail::append_pod(out, ver.patch);

    detail::append_pod(out, snap->building_id.value());
    detail::append_pod(out, snap->version);
    detail::append_pod(out, snap->captured_at.nanoseconds());
    detail::append_pod(out, static_cast<std::uint8_t>(snap->captured_at.domain()));

    detail::append_pod(out, static_cast<std::uint32_t>(snap->doors.size()));
    for (const auto& d : snap->doors) {
        detail::append_pod(out, d.door_id.value());
        detail::append_pod(out, static_cast<std::uint8_t>(d.status));
        serialize_meta(out, d.meta, ok);
    }

    detail::append_pod(out, static_cast<std::uint32_t>(snap->elevators.size()));
    for (const auto& e : snap->elevators) {
        detail::append_pod(out, e.elevator_id.value());
        detail::append_pod(out, static_cast<std::uint8_t>(e.status));
        detail::append_pod(out, e.current_floor_id.value());
        serialize_meta(out, e.meta, ok);
    }

    detail::append_pod(out, static_cast<std::uint32_t>(snap->stairs.size()));
    for (const auto& s : snap->stairs) {
        detail::append_pod(out, s.stair_id.value());
        detail::append_pod(out, static_cast<std::uint8_t>(s.accessibility));
        serialize_meta(out, s.meta, ok);
    }

    detail::append_pod(out, static_cast<std::uint32_t>(snap->exits.size()));
    for (const auto& ex : snap->exits) {
        detail::append_pod(out, ex.exit_id.value());
        detail::append_pod(out, static_cast<std::uint8_t>(ex.availability));
        serialize_meta(out, ex.meta, ok);
    }

    detail::append_pod(out, static_cast<std::uint32_t>(snap->occupants.size()));
    for (const auto& o : snap->occupants) {
        detail::append_pod(out, o.occupant_id.value());
        detail::append_pod(out, o.floor_id.value());
        detail::append_pod(out, o.zone_id.value());
        detail::append_pod(out, o.position.x);
        detail::append_pod(out, o.position.y);
        detail::append_pod(out, o.position.z);
        detail::append_pod(out, o.estimated_count);
        detail::append_pod(out, static_cast<std::uint8_t>(o.mobility_impaired ? 1U : 0U));
        serialize_meta(out, o.meta, ok);
    }

    detail::append_pod(out, static_cast<std::uint32_t>(snap->firefighters.size()));
    for (const auto& f : snap->firefighters) {
        detail::append_pod(out, f.firefighter_id.value());
        detail::append_pod(out, f.floor_id.value());
        detail::append_pod(out, f.zone_id.value());
        detail::append_pod(out, f.position.x);
        detail::append_pod(out, f.position.y);
        detail::append_pod(out, f.position.z);
        if (!detail::append_bounded_string(out, f.callsign, kMaxDynamicStringBytes)) {
            return {};
        }
        detail::append_pod(out, static_cast<std::uint8_t>(f.duty_status));
        serialize_meta(out, f.meta, ok);
    }

    detail::append_pod(out, static_cast<std::uint32_t>(snap->commanders.size()));
    for (const auto& c : snap->commanders) {
        detail::append_pod(out, c.commander_id.value());
        if (!detail::append_bounded_string(out, c.callsign, kMaxDynamicStringBytes) ||
            !detail::append_bounded_string(out, c.role, kMaxDynamicStringBytes)) {
            return {};
        }
        detail::append_pod(out, static_cast<std::uint8_t>(c.on_scene ? 1U : 0U));
        serialize_meta(out, c.meta, ok);
    }

    return ok ? out : std::vector<std::uint8_t>{};
}

bool DynamicBuildingStateSerializer::deserialize_bytes(const std::vector<std::uint8_t>& data,
                                                       serialization::Serializable& out_obj) const {
    auto* snap = dynamic_cast<DynamicBuildingStateSnapshot*>(&out_obj);
    if (snap == nullptr) {
        return false;
    }

    std::size_t offset = 0U;
    std::uint32_t magic = 0U;
    serialization::ContractVersion ver{};
    if (!detail::read_pod(data, offset, magic) || magic != kDynamicStateMagic) {
        return false;
    }
    if (!detail::read_pod(data, offset, ver.major) ||
        !detail::read_pod(data, offset, ver.minor) ||
        !detail::read_pod(data, offset, ver.patch) ||
        !ver.is_forward_compatible_with(kDynamicStateContractVersion)) {
        return false;
    }

    DynamicBuildingStateSnapshot parsed;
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

    std::uint32_t d_cnt = 0U;
    if (!detail::read_pod(data, offset, d_cnt) || d_cnt > kMaxDynamicEntities) {
        return false;
    }
    parsed.doors.reserve(d_cnt);
    for (std::uint32_t i = 0U; i < d_cnt; ++i) {
        DoorDynamicState d;
        std::uint64_t did = 0U;
        std::uint8_t st = 0U;
        if (!detail::read_pod(data, offset, did) || !detail::read_pod(data, offset, st) ||
            st > static_cast<std::uint8_t>(DoorDynamicStatus::Breached) ||
            !deserialize_meta(data, offset, d.meta)) {
            return false;
        }
        d.door_id = DoorId(did);
        d.status = static_cast<DoorDynamicStatus>(st);
        parsed.doors.push_back(std::move(d));
    }

    std::uint32_t e_cnt = 0U;
    if (!detail::read_pod(data, offset, e_cnt) || e_cnt > kMaxDynamicEntities) {
        return false;
    }
    parsed.elevators.reserve(e_cnt);
    for (std::uint32_t i = 0U; i < e_cnt; ++i) {
        ElevatorDynamicState e;
        std::uint64_t eid = 0U;
        std::uint8_t st = 0U;
        std::uint64_t fid = 0U;
        if (!detail::read_pod(data, offset, eid) || !detail::read_pod(data, offset, st) ||
            st > static_cast<std::uint8_t>(ElevatorDynamicStatus::Faulted) ||
            !detail::read_pod(data, offset, fid) ||
            !deserialize_meta(data, offset, e.meta)) {
            return false;
        }
        e.elevator_id = domain::ids::ElevatorId(eid);
        e.status = static_cast<ElevatorDynamicStatus>(st);
        e.current_floor_id = domain::ids::FloorId(fid);
        parsed.elevators.push_back(std::move(e));
    }

    std::uint32_t s_cnt = 0U;
    if (!detail::read_pod(data, offset, s_cnt) || s_cnt > kMaxDynamicEntities) {
        return false;
    }
    parsed.stairs.reserve(s_cnt);
    for (std::uint32_t i = 0U; i < s_cnt; ++i) {
        StairDynamicState s;
        std::uint64_t sid = 0U;
        std::uint8_t acc = 0U;
        if (!detail::read_pod(data, offset, sid) || !detail::read_pod(data, offset, acc) ||
            acc > static_cast<std::uint8_t>(PassageStatus::Blocked) ||
            !deserialize_meta(data, offset, s.meta)) {
            return false;
        }
        s.stair_id = domain::ids::StairId(sid);
        s.accessibility = static_cast<PassageStatus>(acc);
        parsed.stairs.push_back(std::move(s));
    }

    std::uint32_t ex_cnt = 0U;
    if (!detail::read_pod(data, offset, ex_cnt) || ex_cnt > kMaxDynamicEntities) {
        return false;
    }
    parsed.exits.reserve(ex_cnt);
    for (std::uint32_t i = 0U; i < ex_cnt; ++i) {
        ExitDynamicState ex;
        std::uint64_t xid = 0U;
        std::uint8_t av = 0U;
        if (!detail::read_pod(data, offset, xid) || !detail::read_pod(data, offset, av) ||
            av > static_cast<std::uint8_t>(PassageStatus::Blocked) ||
            !deserialize_meta(data, offset, ex.meta)) {
            return false;
        }
        ex.exit_id = domain::ids::ExitId(xid);
        ex.availability = static_cast<PassageStatus>(av);
        parsed.exits.push_back(std::move(ex));
    }

    std::uint32_t o_cnt = 0U;
    if (!detail::read_pod(data, offset, o_cnt) || o_cnt > kMaxDynamicEntities) {
        return false;
    }
    parsed.occupants.reserve(o_cnt);
    for (std::uint32_t i = 0U; i < o_cnt; ++i) {
        OccupantDynamicState o;
        std::uint64_t oid = 0U;
        std::uint64_t fid = 0U;
        std::uint64_t zid = 0U;
        std::uint8_t mob = 0U;
        if (!detail::read_pod(data, offset, oid) || !detail::read_pod(data, offset, fid) ||
            !detail::read_pod(data, offset, zid) ||
            !detail::read_pod(data, offset, o.position.x) ||
            !detail::read_pod(data, offset, o.position.y) ||
            !detail::read_pod(data, offset, o.position.z) ||
            !detail::read_pod(data, offset, o.estimated_count) ||
            !detail::read_pod(data, offset, mob) ||
            !deserialize_meta(data, offset, o.meta)) {
            return false;
        }
        o.occupant_id = domain::ids::OccupantId(oid);
        o.floor_id = domain::ids::FloorId(fid);
        o.zone_id = domain::ids::ZoneId(zid);
        o.mobility_impaired = (mob != 0U);
        parsed.occupants.push_back(std::move(o));
    }

    std::uint32_t f_cnt = 0U;
    if (!detail::read_pod(data, offset, f_cnt) || f_cnt > kMaxDynamicEntities) {
        return false;
    }
    parsed.firefighters.reserve(f_cnt);
    for (std::uint32_t i = 0U; i < f_cnt; ++i) {
        FirefighterDynamicState f;
        std::uint64_t ffid = 0U;
        std::uint64_t fid = 0U;
        std::uint64_t zid = 0U;
        std::uint8_t ds = 0U;
        if (!detail::read_pod(data, offset, ffid) || !detail::read_pod(data, offset, fid) ||
            !detail::read_pod(data, offset, zid) ||
            !detail::read_pod(data, offset, f.position.x) ||
            !detail::read_pod(data, offset, f.position.y) ||
            !detail::read_pod(data, offset, f.position.z) ||
            !detail::read_bounded_string(data, offset, f.callsign, kMaxDynamicStringBytes) ||
            !detail::read_pod(data, offset, ds) ||
            ds > static_cast<std::uint8_t>(FirefighterDutyStatus::NeedsAssistance) ||
            !deserialize_meta(data, offset, f.meta)) {
            return false;
        }
        f.firefighter_id = domain::ids::FirefighterId(ffid);
        f.floor_id = domain::ids::FloorId(fid);
        f.zone_id = domain::ids::ZoneId(zid);
        f.duty_status = static_cast<FirefighterDutyStatus>(ds);
        parsed.firefighters.push_back(std::move(f));
    }

    std::uint32_t c_cnt = 0U;
    if (!detail::read_pod(data, offset, c_cnt) || c_cnt > kMaxDynamicEntities) {
        return false;
    }
    parsed.commanders.reserve(c_cnt);
    for (std::uint32_t i = 0U; i < c_cnt; ++i) {
        CommanderDynamicState c;
        std::uint64_t cid = 0U;
        std::uint8_t os = 0U;
        if (!detail::read_pod(data, offset, cid) ||
            !detail::read_bounded_string(data, offset, c.callsign, kMaxDynamicStringBytes) ||
            !detail::read_bounded_string(data, offset, c.role, kMaxDynamicStringBytes) ||
            !detail::read_pod(data, offset, os) ||
            !deserialize_meta(data, offset, c.meta)) {
            return false;
        }
        c.commander_id = domain::ids::CommanderId(cid);
        c.on_scene = (os != 0U);
        parsed.commanders.push_back(std::move(c));
    }

    if (ver.minor == kDynamicStateContractVersion.minor && offset != data.size()) {
        return false;
    }

    *snap = std::move(parsed);
    return true;
}

} // namespace firevision::building_state
