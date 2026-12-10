#include "firevision/building_state/delta_engine.hpp"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>

#include "binary_codec_helpers.hpp"
#include "firevision/building_state/world_state_manager.hpp"

namespace firevision::building_state {

namespace {

std::uint64_t fnv1a_delta_bytes(const std::uint8_t* data, std::size_t len) noexcept {
    constexpr std::uint64_t kOffsetBasis = 14695981039346656037ULL;
    constexpr std::uint64_t kPrime = 1099511628211ULL;
    std::uint64_t h = kOffsetBasis;
    for (std::size_t i = 0U; i < len; ++i) {
        h ^= data[i];
        h *= kPrime;
    }
    return h;
}

std::uint64_t snapshot_hash_delta(const WorldStateSnapshot& snap) noexcept {
    constexpr std::uint64_t kPrime = 1099511628211ULL;
    auto mix = [&](std::uint64_t h, std::uint64_t val) {
        for (int i = 0; i < 8; ++i) {
            h ^= static_cast<std::uint8_t>((val >> (i * 8)) & 0xFFU);
            h *= kPrime;
        }
        return h;
    };
    std::uint64_t h = 14695981039346656037ULL;
    h = mix(h, snap.building_id.value());
    h = mix(h, snap.bsm_version);
    h = mix(h, snap.map_revision);
    h = mix(h, snap.dynamic_state.version);
    h = mix(h, snap.environment.version);
    h = mix(h, static_cast<std::uint64_t>(snap.sensors.size()));
    h = mix(h, static_cast<std::uint64_t>(snap.environment.hazard_regions.size()));
    return h;
}

template <typename T, typename KeyFn>
void diff_collection(const std::vector<T>& base_vec,
                     const std::vector<T>& target_vec,
                     KeyFn&& get_key,
                     std::vector<EntityDelta<T>>& out_deltas,
                     DeltaStatistics& stats) {
    stats.baseline_entity_count += base_vec.size();

    std::unordered_map<std::uint64_t, const T*> base_map;
    base_map.reserve(base_vec.size());
    for (const auto& item : base_vec) {
        base_map.emplace(get_key(item), &item);
    }

    std::unordered_map<std::uint64_t, const T*> target_map;
    target_map.reserve(target_vec.size());
    for (const auto& item : target_vec) {
        target_map.emplace(get_key(item), &item);
    }

    for (const auto& tgt : target_vec) {
        const std::uint64_t id = get_key(tgt);
        const auto bit = base_map.find(id);
        if (bit == base_map.end()) {
            out_deltas.push_back(EntityDelta<T>{DeltaOp::Insert, id, std::nullopt, tgt});
            ++stats.inserts;
        } else if (!(*bit->second == tgt)) {
            out_deltas.push_back(EntityDelta<T>{DeltaOp::Update, id, *bit->second, tgt});
            ++stats.updates;
        } else {
            ++stats.noops;
        }
    }

    for (const auto& base : base_vec) {
        const std::uint64_t id = get_key(base);
        if (target_map.find(id) == target_map.end()) {
            out_deltas.push_back(EntityDelta<T>{DeltaOp::Delete, id, base, std::nullopt});
            ++stats.deletes;
        }
    }

    std::sort(out_deltas.begin(), out_deltas.end(),
              [](const EntityDelta<T>& a, const EntityDelta<T>& b) {
                  return a.entity_id < b.entity_id;
              });
}

template <typename Opt>
void assign_opt(Opt& dst, const Opt& src) {
    if (src.has_value()) {
        dst.emplace(*src);
    } else {
        dst.reset();
    }
}

template <typename T>
void compose_collection(const std::vector<EntityDelta<T>>& first,
                        const std::vector<EntityDelta<T>>& second,
                        std::vector<EntityDelta<T>>& out,
                        DeltaStatistics& stats) {
    std::unordered_map<std::uint64_t, EntityDelta<T>> merged;
    merged.reserve(first.size() + second.size());

    for (const auto& d1 : first) {
        if (d1.op != DeltaOp::NoOp) {
            merged.emplace(d1.entity_id, d1);
        }
    }

    for (const auto& d2 : second) {
        if (d2.op == DeltaOp::NoOp) {
            ++stats.noops;
            continue;
        }
        auto it = merged.find(d2.entity_id);
        if (it == merged.end()) {
            merged.emplace(d2.entity_id, d2);
            continue;
        }
        EntityDelta<T>& prev = it->second;
        if (prev.op == DeltaOp::Insert) {
            if (d2.op == DeltaOp::Update) {
                assign_opt(prev.after, d2.after);
            } else if (d2.op == DeltaOp::Delete) {
                // Insert followed by Delete cancels cleanly -> NoOp
                merged.erase(it);
                ++stats.noops;
            }
        } else if (prev.op == DeltaOp::Update) {
            if (d2.op == DeltaOp::Update) {
                if (prev.before.has_value() && d2.after.has_value() &&
                    *prev.before == *d2.after) {
                    merged.erase(it);
                    ++stats.noops;
                } else {
                    assign_opt(prev.after, d2.after);
                }
            } else if (d2.op == DeltaOp::Delete) {
                prev.op = DeltaOp::Delete;
                prev.after.reset();
            }
        } else if (prev.op == DeltaOp::Delete) {
            if (d2.op == DeltaOp::Insert) {
                if (prev.before.has_value() && d2.after.has_value() &&
                    *prev.before == *d2.after) {
                    merged.erase(it);
                    ++stats.noops;
                } else {
                    prev.op = DeltaOp::Update;
                    assign_opt(prev.after, d2.after);
                }
            }
        }
    }

    out.clear();
    out.reserve(merged.size());
    for (auto& kv : merged) {
        switch (kv.second.op) {
            case DeltaOp::Insert: ++stats.inserts; break;
            case DeltaOp::Update: ++stats.updates; break;
            case DeltaOp::Delete: ++stats.deletes; break;
            case DeltaOp::NoOp: ++stats.noops; break;
        }
        out.push_back(std::move(kv.second));
    }
    std::sort(out.begin(), out.end(),
              [](const EntityDelta<T>& a, const EntityDelta<T>& b) {
                  return a.entity_id < b.entity_id;
              });
}

template <typename T>
void validate_entity_list(const std::vector<EntityDelta<T>>& items,
                          DeltaEntityKind kind,
                          DeltaValidationReport& rep) {
    std::unordered_set<std::uint64_t> seen_ids;
    for (const auto& e : items) {
        if (e.entity_id == 0U) {
            rep.issues.push_back(
                DeltaIssue{"DLT-VAL-002", kind, 0U, "EntityDelta entity_id must be > 0"});
        }
        if (!seen_ids.insert(e.entity_id).second) {
            rep.issues.push_back(
                DeltaIssue{"DLT-VAL-003", kind, e.entity_id, "Duplicate entity_id in delta"});
        }
        switch (e.op) {
            case DeltaOp::Insert:
                if (!e.after.has_value() || e.before.has_value()) {
                    rep.issues.push_back(DeltaIssue{
                        "DLT-VAL-004", kind, e.entity_id,
                        "Insert delta requires after without before"});
                }
                break;
            case DeltaOp::Update:
                if (!e.after.has_value()) {
                    rep.issues.push_back(DeltaIssue{
                        "DLT-VAL-005", kind, e.entity_id,
                        "Update delta requires after value"});
                }
                break;
            case DeltaOp::Delete:
                if (!e.before.has_value() || e.after.has_value()) {
                    rep.issues.push_back(DeltaIssue{
                        "DLT-VAL-006", kind, e.entity_id,
                        "Delete delta requires before without after"});
                }
                break;
            case DeltaOp::NoOp:
                break;
        }
    }
}

bool append_sensor_record(std::vector<std::uint8_t>& out, const SensorRegistrationRecord& s) {
    detail::append_pod(out, s.id.value());
    detail::append_pod(out, static_cast<std::uint8_t>(s.type));
    detail::append_pod(out, s.floor_id.value());
    detail::append_pod(out, s.zone_id.value());
    detail::append_pod(out, s.position.x);
    detail::append_pod(out, s.position.y);
    detail::append_pod(out, s.position.z);
    if (!detail::append_bounded_string(out, s.source_id, kMaxSensorStringBytes) ||
        !detail::append_bounded_string(out, s.calibration.calibration_version,
                                       kMaxSensorStringBytes)) {
        return false;
    }
    detail::append_pod(out, static_cast<std::uint8_t>(s.provenance));
    detail::append_pod(out, static_cast<std::uint8_t>(s.health));
    detail::append_pod(out, s.calibration.calibrated_at.nanoseconds());
    detail::append_pod(out, static_cast<std::uint8_t>(s.calibration.calibrated_at.domain()));
    detail::append_pod(out, s.calibration.expires_at.nanoseconds());
    detail::append_pod(out, static_cast<std::uint8_t>(s.calibration.expires_at.domain()));
    detail::append_pod(out, s.calibration.scale_factor);
    detail::append_pod(out, s.calibration.offset);
    detail::append_pod(out, static_cast<std::uint8_t>(s.calibration.valid ? 1U : 0U));
    detail::append_pod(out, s.max_reading_age.nanoseconds());
    return true;
}

bool read_sensor_record(const std::vector<std::uint8_t>& data,
                        std::size_t& offset,
                        SensorRegistrationRecord& s) {
    std::uint64_t sid = 0U;
    std::uint64_t fid = 0U;
    std::uint64_t zid = 0U;
    std::uint8_t stype = 0U;
    std::uint8_t prov = 0U;
    std::uint8_t health = 0U;
    std::uint64_t cal_ns = 0U;
    std::uint8_t cal_dom = 0U;
    std::uint64_t exp_ns = 0U;
    std::uint8_t exp_dom = 0U;
    std::uint8_t cal_valid = 0U;
    std::int64_t age_ns = 0;

    if (!detail::read_pod(data, offset, sid) ||
        !detail::read_pod(data, offset, stype) ||
        !detail::read_pod(data, offset, fid) ||
        !detail::read_pod(data, offset, zid) ||
        !detail::read_pod(data, offset, s.position.x) ||
        !detail::read_pod(data, offset, s.position.y) ||
        !detail::read_pod(data, offset, s.position.z) ||
        !detail::read_bounded_string(data, offset, s.source_id, kMaxSensorStringBytes) ||
        !detail::read_bounded_string(data, offset, s.calibration.calibration_version,
                                     kMaxSensorStringBytes) ||
        !detail::read_pod(data, offset, prov) ||
        !detail::read_pod(data, offset, health) ||
        !detail::read_pod(data, offset, cal_ns) ||
        !detail::read_pod(data, offset, cal_dom) ||
        !detail::read_pod(data, offset, exp_ns) ||
        !detail::read_pod(data, offset, exp_dom) ||
        !detail::read_pod(data, offset, s.calibration.scale_factor) ||
        !detail::read_pod(data, offset, s.calibration.offset) ||
        !detail::read_pod(data, offset, cal_valid) ||
        !detail::read_pod(data, offset, age_ns)) {
        return false;
    }

    if (cal_dom > static_cast<std::uint8_t>(time::ClockDomain::System) ||
        exp_dom > static_cast<std::uint8_t>(time::ClockDomain::System)) {
        return false;
    }

    s.id = domain::ids::SensorId(sid);
    s.type = static_cast<SensorType>(stype);
    s.floor_id = domain::ids::FloorId(fid);
    s.zone_id = domain::ids::ZoneId(zid);
    s.provenance = static_cast<ProvenanceKind>(prov);
    s.health = static_cast<SensorHealthStatus>(health);
    s.calibration.calibrated_at = time::Timestamp(cal_ns, static_cast<time::ClockDomain>(cal_dom));
    s.calibration.expires_at = time::Timestamp(exp_ns, static_cast<time::ClockDomain>(exp_dom));
    s.calibration.valid = (cal_valid != 0U);
    s.max_reading_age = time::Duration::from_nanoseconds(age_ns);
    return true;
}

void append_blob_section(std::vector<std::uint8_t>& out, const std::vector<std::uint8_t>& sec) {
    detail::append_pod(out, static_cast<std::uint32_t>(sec.size()));
    out.insert(out.end(), sec.begin(), sec.end());
}

bool read_blob_section(const std::vector<std::uint8_t>& data,
                       std::size_t& offset,
                       std::vector<std::uint8_t>& out_sec) {
    std::uint32_t len = 0U;
    if (!detail::read_pod(data, offset, len) ||
        offset + static_cast<std::size_t>(len) > data.size()) {
        return false;
    }
    out_sec.assign(data.begin() + static_cast<std::ptrdiff_t>(offset),
                   data.begin() + static_cast<std::ptrdiff_t>(offset + len));
    offset += static_cast<std::size_t>(len);
    return true;
}

template <typename T, typename KeyFn>
void pair_delta_from_snapshots(const std::vector<EntityDelta<T>>& existing_ops,
                               const std::vector<T>& before_items,
                               const std::vector<T>& after_items,
                               KeyFn&& get_key,
                               std::vector<EntityDelta<T>>& out_vec) {
    std::unordered_map<std::uint64_t, T> bmap;
    for (const auto& b : before_items) {
        bmap.emplace(get_key(b), b);
    }
    std::unordered_map<std::uint64_t, T> amap;
    for (const auto& a : after_items) {
        amap.emplace(get_key(a), a);
    }
    out_vec.clear();
    out_vec.reserve(existing_ops.size());
    for (const auto& op_meta : existing_ops) {
        EntityDelta<T> d;
        d.op = op_meta.op;
        d.entity_id = op_meta.entity_id;
        if (const auto bit = bmap.find(d.entity_id); bit != bmap.end()) {
            d.before = bit->second;
        }
        if (const auto ait = amap.find(d.entity_id); ait != amap.end()) {
            d.after = ait->second;
        }
        out_vec.push_back(std::move(d));
    }
}

template <typename T, typename KeyFn>
void apply_entity_deltas(std::vector<T>& collection,
                         const std::vector<EntityDelta<T>>& deltas,
                         KeyFn&& get_key,
                         DeltaEntityKind kind,
                         ConflictResolutionPolicy policy,
                         DeltaMergeResult& result) {
    std::unordered_map<std::uint64_t, std::size_t> index_by_id;
    index_by_id.reserve(collection.size());
    for (std::size_t i = 0U; i < collection.size(); ++i) {
        index_by_id.emplace(get_key(collection[i]), i);
    }

    for (const auto& d : deltas) {
        if (d.op == DeltaOp::NoOp) {
            ++result.statistics.noops;
            continue;
        }
        const auto it = index_by_id.find(d.entity_id);
        const bool exists = (it != index_by_id.end());

        if (d.op == DeltaOp::Insert) {
            if (exists) {
                ++result.statistics.conflicts;
                result.conflicts.push_back(
                    DeltaConflict{kind, d.entity_id, "Insert conflict: entity already exists"});
                if (policy == ConflictResolutionPolicy::FailOnConflict) {
                    return;
                }
                if (policy == ConflictResolutionPolicy::LastWriterWins && d.after.has_value()) {
                    collection[it->second] = *d.after;
                    ++result.statistics.updates;
                }
                continue;
            }
            if (d.after.has_value()) {
                index_by_id.emplace(d.entity_id, collection.size());
                collection.push_back(*d.after);
                ++result.statistics.inserts;
            }
        } else if (d.op == DeltaOp::Update) {
            if (!exists) {
                ++result.statistics.conflicts;
                result.conflicts.push_back(
                    DeltaConflict{kind, d.entity_id, "Update conflict: entity does not exist"});
                if (policy == ConflictResolutionPolicy::FailOnConflict) {
                    return;
                }
                if (policy == ConflictResolutionPolicy::LastWriterWins && d.after.has_value()) {
                    index_by_id.emplace(d.entity_id, collection.size());
                    collection.push_back(*d.after);
                    ++result.statistics.inserts;
                }
                continue;
            }
            if (d.before.has_value() && !(collection[it->second] == *d.before)) {
                ++result.statistics.conflicts;
                result.conflicts.push_back(
                    DeltaConflict{kind, d.entity_id, "Update conflict: base state diverged"});
                if (policy == ConflictResolutionPolicy::FailOnConflict) {
                    return;
                }
                if (policy == ConflictResolutionPolicy::KeepBase) {
                    continue;
                }
            }
            if (d.after.has_value()) {
                collection[it->second] = *d.after;
                ++result.statistics.updates;
            }
        } else if (d.op == DeltaOp::Delete) {
            if (!exists) {
                ++result.statistics.conflicts;
                result.conflicts.push_back(
                    DeltaConflict{kind, d.entity_id, "Delete conflict: entity already absent"});
                if (policy == ConflictResolutionPolicy::FailOnConflict) {
                    return;
                }
                continue;
            }
            if (d.before.has_value() && !(collection[it->second] == *d.before)) {
                ++result.statistics.conflicts;
                result.conflicts.push_back(
                    DeltaConflict{kind, d.entity_id, "Delete conflict: base state diverged"});
                if (policy == ConflictResolutionPolicy::FailOnConflict) {
                    return;
                }
                if (policy == ConflictResolutionPolicy::KeepBase) {
                    continue;
                }
            }
            const std::size_t idx = it->second;
            const std::size_t last = collection.size() - 1U;
            if (idx != last) {
                collection[idx] = std::move(collection[last]);
                index_by_id[get_key(collection[idx])] = idx;
            }
            collection.pop_back();
            index_by_id.erase(it);
            ++result.statistics.deletes;
        }
    }

    std::sort(collection.begin(), collection.end(),
              [&](const T& a, const T& b) { return get_key(a) < get_key(b); });
}

template <typename T>
std::vector<EntityDelta<T>> invert_deltas(const std::vector<EntityDelta<T>>& forward) {
    std::vector<EntityDelta<T>> inv;
    inv.reserve(forward.size());
    for (const auto& d : forward) {
        EntityDelta<T> r;
        r.entity_id = d.entity_id;
        switch (d.op) {
            case DeltaOp::Insert:
                r.op = DeltaOp::Delete;
                r.before = d.after;
                break;
            case DeltaOp::Delete:
                r.op = DeltaOp::Insert;
                r.after = d.before;
                break;
            case DeltaOp::Update:
                r.op = DeltaOp::Update;
                r.before = d.after;
                r.after = d.before;
                break;
            case DeltaOp::NoOp:
                r.op = DeltaOp::NoOp;
                break;
        }
        inv.push_back(std::move(r));
    }
    return inv;
}

} // namespace

BuildingStateDelta::BuildingStateDelta(const BuildingStateDelta& other)
    : building_id(other.building_id),
      base_version(other.base_version),
      target_version(other.target_version),
      map_revision(other.map_revision),
      delta_sequence(other.delta_sequence),
      created_at(other.created_at),
      has_time_sync(other.has_time_sync),
      time_sync(other.time_sync),
      degraded_changed(other.degraded_changed),
      degraded_before(other.degraded_before),
      degraded_after(other.degraded_after),
      degraded_reason_before(other.degraded_reason_before),
      degraded_reason_after(other.degraded_reason_after) {
    detail::copy_vector_bounded(doors, other.doors);
    detail::copy_vector_bounded(elevators, other.elevators);
    detail::copy_vector_bounded(stairs, other.stairs);
    detail::copy_vector_bounded(exits, other.exits);
    detail::copy_vector_bounded(occupants, other.occupants);
    detail::copy_vector_bounded(firefighters, other.firefighters);
    detail::copy_vector_bounded(commanders, other.commanders);
    detail::copy_vector_bounded(sensors, other.sensors);
    detail::copy_vector_bounded(zone_conditions, other.zone_conditions);
    detail::copy_vector_bounded(hazard_regions, other.hazard_regions);
}

BuildingStateDelta& BuildingStateDelta::operator=(const BuildingStateDelta& other) {
    if (this == &other) {
        return *this;
    }
    BuildingStateDelta copy(other);
    *this = std::move(copy);
    return *this;
}

// ============================================================================
// DeltaValidator
// ============================================================================

DeltaValidationReport DeltaValidator::validate(const BuildingStateDelta& delta) const {
    DeltaValidationReport rep;
    if (!delta.schema_version().is_forward_compatible_with(kBuildingDeltaContractVersion)) {
        rep.issues.push_back(DeltaIssue{
            "DLT-VAL-000", DeltaEntityKind::WorldMetadata, 0U, "Incompatible delta contract version"});
    }
    if (!delta.building_id.is_valid()) {
        rep.issues.push_back(DeltaIssue{
            "DLT-VAL-001", DeltaEntityKind::WorldMetadata, 0U, "BuildingId must be valid"});
    }
    if (delta.has_time_sync && !delta.time_sync.is_valid()) {
        rep.issues.push_back(DeltaIssue{
            "DLT-VAL-007", DeltaEntityKind::WorldMetadata, 0U, "TimeSyncMetadata is invalid"});
    }

    validate_entity_list(delta.doors, DeltaEntityKind::Door, rep);
    validate_entity_list(delta.elevators, DeltaEntityKind::Elevator, rep);
    validate_entity_list(delta.stairs, DeltaEntityKind::Stair, rep);
    validate_entity_list(delta.exits, DeltaEntityKind::Exit, rep);
    validate_entity_list(delta.occupants, DeltaEntityKind::Occupant, rep);
    validate_entity_list(delta.firefighters, DeltaEntityKind::Firefighter, rep);
    validate_entity_list(delta.commanders, DeltaEntityKind::Commander, rep);
    validate_entity_list(delta.sensors, DeltaEntityKind::Sensor, rep);
    validate_entity_list(delta.zone_conditions, DeltaEntityKind::ZoneCondition, rep);
    validate_entity_list(delta.hazard_regions, DeltaEntityKind::HazardRegion, rep);

    rep.valid = rep.issues.empty();
    return rep;
}

// ============================================================================
// DeltaEncoder
// ============================================================================

BuildingStateDelta DeltaEncoder::compute_delta(const WorldStateSnapshot& base,
                                               const WorldStateSnapshot& target,
                                               DeltaStatistics* out_stats) const {
    DeltaStatistics stats;
    BuildingStateDelta delta;
    delta.building_id = target.building_id.is_valid() ? target.building_id : base.building_id;
    delta.base_version = base.bsm_version;
    delta.target_version = target.bsm_version;
    delta.map_revision = target.map_revision;
    delta.delta_sequence = target.bsm_version;
    delta.created_at = target.captured_at;

    if (target.last_update_time.is_valid()) {
        delta.has_time_sync = true;
        delta.time_sync = target.last_update_time;
    }
    if (base.degraded != target.degraded || base.degraded_reason != target.degraded_reason) {
        delta.degraded_changed = true;
        delta.degraded_before = base.degraded;
        delta.degraded_after = target.degraded;
        delta.degraded_reason_before = base.degraded_reason;
        delta.degraded_reason_after = target.degraded_reason;
    }

    diff_collection(base.dynamic_state.doors, target.dynamic_state.doors,
                    [](const DoorDynamicState& d) { return d.door_id.value(); },
                    delta.doors, stats);
    diff_collection(base.dynamic_state.elevators, target.dynamic_state.elevators,
                    [](const ElevatorDynamicState& e) { return e.elevator_id.value(); },
                    delta.elevators, stats);
    diff_collection(base.dynamic_state.stairs, target.dynamic_state.stairs,
                    [](const StairDynamicState& s) { return s.stair_id.value(); },
                    delta.stairs, stats);
    diff_collection(base.dynamic_state.exits, target.dynamic_state.exits,
                    [](const ExitDynamicState& ex) { return ex.exit_id.value(); },
                    delta.exits, stats);
    diff_collection(base.dynamic_state.occupants, target.dynamic_state.occupants,
                    [](const OccupantDynamicState& o) { return o.occupant_id.value(); },
                    delta.occupants, stats);
    diff_collection(base.dynamic_state.firefighters, target.dynamic_state.firefighters,
                    [](const FirefighterDynamicState& f) { return f.firefighter_id.value(); },
                    delta.firefighters, stats);
    diff_collection(base.dynamic_state.commanders, target.dynamic_state.commanders,
                    [](const CommanderDynamicState& c) { return c.commander_id.value(); },
                    delta.commanders, stats);
    diff_collection(base.sensors, target.sensors,
                    [](const SensorRegistrationRecord& s) { return s.id.value(); },
                    delta.sensors, stats);
    diff_collection(base.environment.zone_conditions, target.environment.zone_conditions,
                    [](const EnvironmentalZoneCondition& z) { return z.zone_id.value(); },
                    delta.zone_conditions, stats);
    diff_collection(base.environment.hazard_regions, target.environment.hazard_regions,
                    [](const HazardRegion& h) { return h.id.value(); },
                    delta.hazard_regions, stats);

    if (out_stats != nullptr) {
        *out_stats = stats;
    }
    return delta;
}

core::Result<BuildingStateDelta> DeltaEncoder::compose(const BuildingStateDelta& first,
                                                       const BuildingStateDelta& second,
                                                       DeltaStatistics* out_stats) const {
    if (first.building_id != second.building_id || first.map_revision != second.map_revision) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Cannot compose deltas from different buildings/revisions");
    }
    if (first.target_version != second.base_version) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Cannot compose non-contiguous delta versions");
    }

    DeltaStatistics stats;
    BuildingStateDelta merged;
    merged.building_id = first.building_id;
    merged.base_version = first.base_version;
    merged.target_version = second.target_version;
    merged.map_revision = second.map_revision;
    merged.delta_sequence = second.delta_sequence;
    merged.created_at = second.created_at;
    merged.has_time_sync = second.has_time_sync ? true : first.has_time_sync;
    merged.time_sync = second.has_time_sync ? second.time_sync : first.time_sync;

    if (first.degraded_changed || second.degraded_changed) {
        const bool deg_before =
            first.degraded_changed ? first.degraded_before : second.degraded_before;
        const bool deg_after =
            second.degraded_changed ? second.degraded_after : first.degraded_after;
        const std::string& rsn_before =
            first.degraded_changed ? first.degraded_reason_before : second.degraded_reason_before;
        const std::string& rsn_after =
            second.degraded_changed ? second.degraded_reason_after : first.degraded_reason_after;
        if (deg_before != deg_after || rsn_before != rsn_after) {
            merged.degraded_changed = true;
            merged.degraded_before = deg_before;
            merged.degraded_after = deg_after;
            merged.degraded_reason_before = rsn_before;
            merged.degraded_reason_after = rsn_after;
        }
    }

    compose_collection(first.doors, second.doors, merged.doors, stats);
    compose_collection(first.elevators, second.elevators, merged.elevators, stats);
    compose_collection(first.stairs, second.stairs, merged.stairs, stats);
    compose_collection(first.exits, second.exits, merged.exits, stats);
    compose_collection(first.occupants, second.occupants, merged.occupants, stats);
    compose_collection(first.firefighters, second.firefighters, merged.firefighters, stats);
    compose_collection(first.commanders, second.commanders, merged.commanders, stats);
    compose_collection(first.sensors, second.sensors, merged.sensors, stats);
    compose_collection(first.zone_conditions, second.zone_conditions, merged.zone_conditions, stats);
    compose_collection(first.hazard_regions, second.hazard_regions, merged.hazard_regions, stats);

    if (out_stats != nullptr) {
        *out_stats = stats;
    }
    return merged;
}

std::vector<std::uint8_t> DeltaEncoder::serialize_bytes(
    const serialization::Serializable& obj) const {
    const auto* d = dynamic_cast<const BuildingStateDelta*>(&obj);
    if (d == nullptr || !d->building_id.is_valid()) {
        return {};
    }

    std::vector<std::uint8_t> out;
    out.reserve(512U);

    detail::append_pod(out, kBuildingDeltaMagic);
    const auto ver = d->schema_version();
    detail::append_pod(out, ver.major);
    detail::append_pod(out, ver.minor);
    detail::append_pod(out, ver.patch);

    detail::append_pod(out, d->building_id.value());
    detail::append_pod(out, d->base_version);
    detail::append_pod(out, d->target_version);
    detail::append_pod(out, d->map_revision);
    detail::append_pod(out, d->delta_sequence);
    detail::append_pod(out, d->created_at.nanoseconds());
    detail::append_pod(out, static_cast<std::uint8_t>(d->created_at.domain()));

    detail::append_pod(out, static_cast<std::uint8_t>(d->has_time_sync ? 1U : 0U));
    if (d->has_time_sync) {
        detail::append_pod(out, d->time_sync.timestamp.nanoseconds());
        detail::append_pod(out, static_cast<std::uint8_t>(d->time_sync.timestamp.domain()));
        detail::append_pod(out, static_cast<std::uint8_t>(d->time_sync.clock_kind));
        detail::append_pod(out, d->time_sync.monotonic_time.nanoseconds());
        detail::append_pod(out, static_cast<std::uint8_t>(d->time_sync.monotonic_time.domain()));
        detail::append_pod(out, d->time_sync.sequence_number);
        detail::append_pod(out, d->time_sync.latency.nanoseconds());
        detail::append_pod(out, d->time_sync.confidence);
        detail::append_pod(out, static_cast<std::uint8_t>(d->time_sync.sync_status));
        if (!detail::append_bounded_string(out, d->time_sync.clock_id, 128U) ||
            !detail::append_bounded_string(out, d->time_sync.source, 128U)) {
            return {};
        }
    }

    detail::append_pod(out, static_cast<std::uint8_t>(d->degraded_changed ? 1U : 0U));
    if (d->degraded_changed) {
        detail::append_pod(out, static_cast<std::uint8_t>(d->degraded_before ? 1U : 0U));
        detail::append_pod(out, static_cast<std::uint8_t>(d->degraded_after ? 1U : 0U));
        if (!detail::append_bounded_string(out, d->degraded_reason_before, 128U) ||
            !detail::append_bounded_string(out, d->degraded_reason_after, 128U)) {
            return {};
        }
    }

    // Encode operation headers only (before/after items encoded below ONLY for changed items)
    auto write_ops = [&](const auto& vec) {
        detail::append_pod(out, static_cast<std::uint32_t>(vec.size()));
        for (const auto& item : vec) {
            detail::append_pod(out, static_cast<std::uint8_t>(item.op));
            detail::append_pod(out, item.entity_id);
        }
    };
    write_ops(d->doors);
    write_ops(d->elevators);
    write_ops(d->stairs);
    write_ops(d->exits);
    write_ops(d->occupants);
    write_ops(d->firefighters);
    write_ops(d->commanders);
    write_ops(d->zone_conditions);
    write_ops(d->hazard_regions);

    // Pack dynamic "before" and "after" sub-snapshots containing ONLY changed objects
    DynamicBuildingStateSnapshot dyn_before;
    DynamicBuildingStateSnapshot dyn_after;
    dyn_before.building_id = d->building_id;
    dyn_after.building_id = d->building_id;

    auto split_dyn = [](const auto& deltas, auto& before_vec, auto& after_vec) {
        for (const auto& e : deltas) {
            if (e.before.has_value()) before_vec.push_back(*e.before);
            if (e.after.has_value()) after_vec.push_back(*e.after);
        }
    };
    split_dyn(d->doors, dyn_before.doors, dyn_after.doors);
    split_dyn(d->elevators, dyn_before.elevators, dyn_after.elevators);
    split_dyn(d->stairs, dyn_before.stairs, dyn_after.stairs);
    split_dyn(d->exits, dyn_before.exits, dyn_after.exits);
    split_dyn(d->occupants, dyn_before.occupants, dyn_after.occupants);
    split_dyn(d->firefighters, dyn_before.firefighters, dyn_after.firefighters);
    split_dyn(d->commanders, dyn_before.commanders, dyn_after.commanders);

    EnvironmentSnapshot env_before;
    EnvironmentSnapshot env_after;
    env_before.building_id = d->building_id;
    env_after.building_id = d->building_id;
    split_dyn(d->zone_conditions, env_before.zone_conditions, env_after.zone_conditions);
    split_dyn(d->hazard_regions, env_before.hazard_regions, env_after.hazard_regions);

    const auto dyn_has_items = [](const DynamicBuildingStateSnapshot& s) {
        return !s.doors.empty() || !s.elevators.empty() || !s.stairs.empty() || !s.exits.empty() ||
               !s.occupants.empty() || !s.firefighters.empty() || !s.commanders.empty();
    };
    const auto env_has_items = [](const EnvironmentSnapshot& e) {
        return !e.zone_conditions.empty() || !e.hazard_regions.empty();
    };

    const DynamicBuildingStateSerializer dyn_ser;
    const EnvironmentSerializer env_ser;

    append_blob_section(out, dyn_has_items(dyn_before) ? dyn_ser.serialize_bytes(dyn_before)
                                                       : std::vector<std::uint8_t>{});
    append_blob_section(out, dyn_has_items(dyn_after) ? dyn_ser.serialize_bytes(dyn_after)
                                                      : std::vector<std::uint8_t>{});
    append_blob_section(out, env_has_items(env_before) ? env_ser.serialize_bytes(env_before)
                                                       : std::vector<std::uint8_t>{});
    append_blob_section(out, env_has_items(env_after) ? env_ser.serialize_bytes(env_after)
                                                      : std::vector<std::uint8_t>{});

    // Changed sensors only
    detail::append_pod(out, static_cast<std::uint32_t>(d->sensors.size()));
    for (const auto& sd : d->sensors) {
        detail::append_pod(out, static_cast<std::uint8_t>(sd.op));
        detail::append_pod(out, sd.entity_id);
        detail::append_pod(out, static_cast<std::uint8_t>(sd.before.has_value() ? 1U : 0U));
        if (sd.before.has_value() && !append_sensor_record(out, *sd.before)) {
            return {};
        }
        detail::append_pod(out, static_cast<std::uint8_t>(sd.after.has_value() ? 1U : 0U));
        if (sd.after.has_value() && !append_sensor_record(out, *sd.after)) {
            return {};
        }
    }

    const std::uint64_t checksum = fnv1a_delta_bytes(out.data(), out.size());
    detail::append_pod(out, checksum);
    if (out.size() > kMaxDeltaBytes) {
        return {};
    }
    return out;
}

// ============================================================================
// DeltaDecoder
// ============================================================================

bool DeltaDecoder::deserialize_bytes(const std::vector<std::uint8_t>& data,
                                     serialization::Serializable& out_obj) const {
    auto* out = dynamic_cast<BuildingStateDelta*>(&out_obj);
    if (out == nullptr || data.size() > kMaxDeltaBytes ||
        data.size() < sizeof(std::uint64_t) + sizeof(std::uint32_t)) {
        return false;
    }

    const std::size_t payload_end = data.size() - sizeof(std::uint64_t);
    std::uint64_t stored_chk = 0U;
    std::size_t chk_off = payload_end;
    if (!detail::read_pod(data, chk_off, stored_chk) ||
        fnv1a_delta_bytes(data.data(), payload_end) != stored_chk) {
        return false;
    }

    std::vector<std::uint8_t> payload(
        data.begin(), data.begin() + static_cast<std::ptrdiff_t>(payload_end));
    std::size_t offset = 0U;

    std::uint32_t magic = 0U;
    serialization::ContractVersion ver{};
    if (!detail::read_pod(payload, offset, magic) || magic != kBuildingDeltaMagic ||
        !detail::read_pod(payload, offset, ver.major) ||
        !detail::read_pod(payload, offset, ver.minor) ||
        !detail::read_pod(payload, offset, ver.patch) ||
        !ver.is_forward_compatible_with(kBuildingDeltaContractVersion)) {
        return false;
    }

    BuildingStateDelta parsed;
    std::uint64_t bid_raw = 0U;
    std::uint64_t cr_ns = 0U;
    std::uint8_t cr_dom = 0U;
    std::uint8_t has_ts = 0U;

    if (!detail::read_pod(payload, offset, bid_raw) ||
        !detail::read_pod(payload, offset, parsed.base_version) ||
        !detail::read_pod(payload, offset, parsed.target_version) ||
        !detail::read_pod(payload, offset, parsed.map_revision) ||
        !detail::read_pod(payload, offset, parsed.delta_sequence) ||
        !detail::read_pod(payload, offset, cr_ns) ||
        !detail::read_pod(payload, offset, cr_dom) ||
        cr_dom > static_cast<std::uint8_t>(time::ClockDomain::System) ||
        !detail::read_pod(payload, offset, has_ts)) {
        return false;
    }
    parsed.building_id = domain::ids::BuildingId(bid_raw);
    parsed.created_at = time::Timestamp(cr_ns, static_cast<time::ClockDomain>(cr_dom));
    parsed.has_time_sync = (has_ts != 0U);

    if (parsed.has_time_sync) {
        std::uint64_t ts_ns = 0U;
        std::uint8_t ts_dom = 0U;
        std::uint8_t ck = 0U;
        std::uint64_t m_ns = 0U;
        std::uint8_t m_dom = 0U;
        std::int64_t lat_ns = 0;
        std::uint8_t ss = 0U;
        if (!detail::read_pod(payload, offset, ts_ns) ||
            !detail::read_pod(payload, offset, ts_dom) ||
            !detail::read_pod(payload, offset, ck) ||
            !detail::read_pod(payload, offset, m_ns) ||
            !detail::read_pod(payload, offset, m_dom) ||
            !detail::read_pod(payload, offset, parsed.time_sync.sequence_number) ||
            !detail::read_pod(payload, offset, lat_ns) ||
            !detail::read_pod(payload, offset, parsed.time_sync.confidence) ||
            !detail::read_pod(payload, offset, ss) ||
            !detail::read_bounded_string(payload, offset, parsed.time_sync.clock_id, 128U) ||
            !detail::read_bounded_string(payload, offset, parsed.time_sync.source, 128U) ||
            ts_dom > static_cast<std::uint8_t>(time::ClockDomain::System) ||
            m_dom > static_cast<std::uint8_t>(time::ClockDomain::System)) {
            return false;
        }
        parsed.time_sync.timestamp = time::Timestamp(ts_ns, static_cast<time::ClockDomain>(ts_dom));
        parsed.time_sync.clock_kind = static_cast<time::ClockKind>(ck);
        parsed.time_sync.monotonic_time = time::Timestamp(m_ns, static_cast<time::ClockDomain>(m_dom));
        parsed.time_sync.latency = time::Duration::from_nanoseconds(lat_ns);
        parsed.time_sync.sync_status = static_cast<time::ClockSyncStatus>(ss);
    }

    std::uint8_t deg_chg = 0U;
    if (!detail::read_pod(payload, offset, deg_chg)) {
        return false;
    }
    parsed.degraded_changed = (deg_chg != 0U);
    if (parsed.degraded_changed) {
        std::uint8_t db = 0U;
        std::uint8_t da = 0U;
        if (!detail::read_pod(payload, offset, db) ||
            !detail::read_pod(payload, offset, da) ||
            !detail::read_bounded_string(payload, offset, parsed.degraded_reason_before, 128U) ||
            !detail::read_bounded_string(payload, offset, parsed.degraded_reason_after, 128U)) {
            return false;
        }
        parsed.degraded_before = (db != 0U);
        parsed.degraded_after = (da != 0U);
    }

    auto read_ops = [&](auto& vec) -> bool {
        std::uint32_t count = 0U;
        if (!detail::read_pod(payload, offset, count) || count > kMaxDynamicEntities) {
            return false;
        }
        vec.resize(count);
        for (std::uint32_t i = 0U; i < count; ++i) {
            std::uint8_t op_u8 = 0U;
            if (!detail::read_pod(payload, offset, op_u8) ||
                op_u8 > static_cast<std::uint8_t>(DeltaOp::NoOp) ||
                !detail::read_pod(payload, offset, vec[i].entity_id)) {
                return false;
            }
            vec[i].op = static_cast<DeltaOp>(op_u8);
        }
        return true;
    };

    std::vector<EntityDelta<DoorDynamicState>> door_ops;
    std::vector<EntityDelta<ElevatorDynamicState>> elev_ops;
    std::vector<EntityDelta<StairDynamicState>> stair_ops;
    std::vector<EntityDelta<ExitDynamicState>> exit_ops;
    std::vector<EntityDelta<OccupantDynamicState>> occ_ops;
    std::vector<EntityDelta<FirefighterDynamicState>> ffr_ops;
    std::vector<EntityDelta<CommanderDynamicState>> cmd_ops;
    std::vector<EntityDelta<EnvironmentalZoneCondition>> zc_ops;
    std::vector<EntityDelta<HazardRegion>> hz_ops;

    if (!read_ops(door_ops) || !read_ops(elev_ops) || !read_ops(stair_ops) ||
        !read_ops(exit_ops) || !read_ops(occ_ops) || !read_ops(ffr_ops) ||
        !read_ops(cmd_ops) || !read_ops(zc_ops) || !read_ops(hz_ops)) {
        return false;
    }

    std::vector<std::uint8_t> dyn_before_sec;
    std::vector<std::uint8_t> dyn_after_sec;
    std::vector<std::uint8_t> env_before_sec;
    std::vector<std::uint8_t> env_after_sec;
    if (!read_blob_section(payload, offset, dyn_before_sec) ||
        !read_blob_section(payload, offset, dyn_after_sec) ||
        !read_blob_section(payload, offset, env_before_sec) ||
        !read_blob_section(payload, offset, env_after_sec)) {
        return false;
    }

    DynamicBuildingStateSnapshot dyn_before;
    DynamicBuildingStateSnapshot dyn_after;
    EnvironmentSnapshot env_before;
    EnvironmentSnapshot env_after;
    const DynamicBuildingStateSerializer dyn_ser;
    const EnvironmentSerializer env_ser;

    if (!dyn_before_sec.empty() && !dyn_ser.deserialize_bytes(dyn_before_sec, dyn_before)) {
        return false;
    }
    if (!dyn_after_sec.empty() && !dyn_ser.deserialize_bytes(dyn_after_sec, dyn_after)) {
        return false;
    }
    if (!env_before_sec.empty() && !env_ser.deserialize_bytes(env_before_sec, env_before)) {
        return false;
    }
    if (!env_after_sec.empty() && !env_ser.deserialize_bytes(env_after_sec, env_after)) {
        return false;
    }

    pair_delta_from_snapshots(door_ops, dyn_before.doors, dyn_after.doors,
                              [](const DoorDynamicState& x) { return x.door_id.value(); },
                              parsed.doors);
    pair_delta_from_snapshots(elev_ops, dyn_before.elevators, dyn_after.elevators,
                              [](const ElevatorDynamicState& x) { return x.elevator_id.value(); },
                              parsed.elevators);
    pair_delta_from_snapshots(stair_ops, dyn_before.stairs, dyn_after.stairs,
                              [](const StairDynamicState& x) { return x.stair_id.value(); },
                              parsed.stairs);
    pair_delta_from_snapshots(exit_ops, dyn_before.exits, dyn_after.exits,
                              [](const ExitDynamicState& x) { return x.exit_id.value(); },
                              parsed.exits);
    pair_delta_from_snapshots(occ_ops, dyn_before.occupants, dyn_after.occupants,
                              [](const OccupantDynamicState& x) { return x.occupant_id.value(); },
                              parsed.occupants);
    pair_delta_from_snapshots(ffr_ops, dyn_before.firefighters, dyn_after.firefighters,
                              [](const FirefighterDynamicState& x) { return x.firefighter_id.value(); },
                              parsed.firefighters);
    pair_delta_from_snapshots(cmd_ops, dyn_before.commanders, dyn_after.commanders,
                              [](const CommanderDynamicState& x) { return x.commander_id.value(); },
                              parsed.commanders);
    pair_delta_from_snapshots(zc_ops, env_before.zone_conditions, env_after.zone_conditions,
                              [](const EnvironmentalZoneCondition& x) { return x.zone_id.value(); },
                              parsed.zone_conditions);
    pair_delta_from_snapshots(hz_ops, env_before.hazard_regions, env_after.hazard_regions,
                              [](const HazardRegion& x) { return x.id.value(); },
                              parsed.hazard_regions);

    std::uint32_t sensor_count = 0U;
    if (!detail::read_pod(payload, offset, sensor_count) || sensor_count > kMaxRegisteredSensors) {
        return false;
    }
    parsed.sensors.resize(sensor_count);
    for (std::uint32_t i = 0U; i < sensor_count; ++i) {
        std::uint8_t op_u8 = 0U;
        std::uint8_t has_b = 0U;
        std::uint8_t has_a = 0U;
        if (!detail::read_pod(payload, offset, op_u8) ||
            op_u8 > static_cast<std::uint8_t>(DeltaOp::NoOp) ||
            !detail::read_pod(payload, offset, parsed.sensors[i].entity_id) ||
            !detail::read_pod(payload, offset, has_b)) {
            return false;
        }
        parsed.sensors[i].op = static_cast<DeltaOp>(op_u8);
        if (has_b != 0U) {
            SensorRegistrationRecord rec;
            if (!read_sensor_record(payload, offset, rec)) {
                return false;
            }
            parsed.sensors[i].before = std::move(rec);
        }
        if (!detail::read_pod(payload, offset, has_a)) {
            return false;
        }
        if (has_a != 0U) {
            SensorRegistrationRecord rec;
            if (!read_sensor_record(payload, offset, rec)) {
                return false;
            }
            parsed.sensors[i].after = std::move(rec);
        }
    }

    if (offset != payload.size()) {
        return false;
    }

    *out = std::move(parsed);
    return true;
}

core::Result<BuildingStateDelta> DeltaDecoder::decode_delta(
    const std::vector<std::uint8_t>& data) const {
    BuildingStateDelta delta;
    if (!deserialize_bytes(data, delta)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Failed to decode BuildingStateDelta payload");
    }
    return delta;
}

// ============================================================================
// DeltaMerger
// ============================================================================

core::Result<WorldStateSnapshot> DeltaMerger::apply(const WorldStateSnapshot& base,
                                                    const BuildingStateDelta& delta,
                                                    ConflictResolutionPolicy policy,
                                                    DeltaMergeResult* out_details) const {
    DeltaMergeResult local;
    local.resulting_version = base.bsm_version;

    const DeltaValidator validator;
    const DeltaValidationReport val = validator.validate(delta);
    if (!val.valid) {
        local.rolled_back = true;
        ++local.statistics.rollbacks;
        if (out_details != nullptr) {
            *out_details = local;
        }
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     val.issues.front().message);
    }

    if (base.building_id != delta.building_id || base.map_revision != delta.map_revision) {
        local.rolled_back = true;
        ++local.statistics.rollbacks;
        local.conflicts.push_back(DeltaConflict{
            DeltaEntityKind::WorldMetadata, 0U,
            "BuildingId or map_revision mismatch between snapshot and delta"});
        ++local.statistics.conflicts;
        if (out_details != nullptr) {
            *out_details = local;
        }
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "BuildingId/map_revision mismatch");
    }

    if (base.bsm_version != delta.base_version) {
        local.conflicts.push_back(DeltaConflict{
            DeltaEntityKind::WorldMetadata, 0U, "Base BSM version mismatch"});
        ++local.statistics.conflicts;
        if (policy == ConflictResolutionPolicy::FailOnConflict) {
            local.rolled_back = true;
            ++local.statistics.rollbacks;
            if (out_details != nullptr) {
                *out_details = local;
            }
            return core::Status::failure(core::ErrorCode::AlreadyExists,
                                         "Delta base_version conflict (rolled back)");
        }
        if (policy == ConflictResolutionPolicy::KeepBase) {
            if (out_details != nullptr) {
                *out_details = local;
            }
            return base;
        }
    }

    WorldStateSnapshot working = base;
    apply_entity_deltas(working.dynamic_state.doors, delta.doors,
                        [](const DoorDynamicState& x) { return x.door_id.value(); },
                        DeltaEntityKind::Door, policy, local);
    apply_entity_deltas(working.dynamic_state.elevators, delta.elevators,
                        [](const ElevatorDynamicState& x) { return x.elevator_id.value(); },
                        DeltaEntityKind::Elevator, policy, local);
    apply_entity_deltas(working.dynamic_state.stairs, delta.stairs,
                        [](const StairDynamicState& x) { return x.stair_id.value(); },
                        DeltaEntityKind::Stair, policy, local);
    apply_entity_deltas(working.dynamic_state.exits, delta.exits,
                        [](const ExitDynamicState& x) { return x.exit_id.value(); },
                        DeltaEntityKind::Exit, policy, local);
    apply_entity_deltas(working.dynamic_state.occupants, delta.occupants,
                        [](const OccupantDynamicState& x) { return x.occupant_id.value(); },
                        DeltaEntityKind::Occupant, policy, local);
    apply_entity_deltas(working.dynamic_state.firefighters, delta.firefighters,
                        [](const FirefighterDynamicState& x) { return x.firefighter_id.value(); },
                        DeltaEntityKind::Firefighter, policy, local);
    apply_entity_deltas(working.dynamic_state.commanders, delta.commanders,
                        [](const CommanderDynamicState& x) { return x.commander_id.value(); },
                        DeltaEntityKind::Commander, policy, local);
    apply_entity_deltas(working.sensors, delta.sensors,
                        [](const SensorRegistrationRecord& x) { return x.id.value(); },
                        DeltaEntityKind::Sensor, policy, local);
    apply_entity_deltas(working.environment.zone_conditions, delta.zone_conditions,
                        [](const EnvironmentalZoneCondition& x) { return x.zone_id.value(); },
                        DeltaEntityKind::ZoneCondition, policy, local);
    apply_entity_deltas(working.environment.hazard_regions, delta.hazard_regions,
                        [](const HazardRegion& x) { return x.id.value(); },
                        DeltaEntityKind::HazardRegion, policy, local);

    if (policy == ConflictResolutionPolicy::FailOnConflict && !local.conflicts.empty()) {
        local.resulting_version = base.bsm_version;
        local.rolled_back = true;
        ++local.statistics.rollbacks;
        if (out_details != nullptr) {
            *out_details = local;
        }
        return core::Status::failure(core::ErrorCode::AlreadyExists,
                                     local.conflicts.front().reason);
    }

    working.bsm_version = delta.target_version;
    working.dynamic_state.version = delta.target_version;
    working.environment.version = delta.target_version;
    if (delta.created_at.nanoseconds() > 0ULL) {
        working.captured_at = delta.created_at;
        working.dynamic_state.captured_at = delta.created_at;
        working.environment.captured_at = delta.created_at;
    }
    if (delta.has_time_sync) {
        working.last_update_time = delta.time_sync;
    }
    if (delta.degraded_changed) {
        working.degraded = delta.degraded_after;
        working.degraded_reason = delta.degraded_reason_after;
    }
    working.integrity_hash = snapshot_hash_delta(working);

    local.resulting_version = working.bsm_version;
    if (out_details != nullptr) {
        *out_details = local;
    }
    return working;
}

core::Result<WorldStateSnapshot> DeltaMerger::rollback(const WorldStateSnapshot& target,
                                                       const BuildingStateDelta& delta,
                                                       DeltaMergeResult* out_details) const {
    if (target.bsm_version != delta.target_version) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Cannot rollback delta: target snapshot version mismatch");
    }

    BuildingStateDelta inverse;
    inverse.building_id = delta.building_id;
    inverse.base_version = delta.target_version;
    inverse.target_version = delta.base_version;
    inverse.map_revision = delta.map_revision;
    inverse.delta_sequence = delta.delta_sequence;
    inverse.created_at = delta.created_at;
    if (delta.degraded_changed) {
        inverse.degraded_changed = true;
        inverse.degraded_before = delta.degraded_after;
        inverse.degraded_after = delta.degraded_before;
        inverse.degraded_reason_before = delta.degraded_reason_after;
        inverse.degraded_reason_after = delta.degraded_reason_before;
    }

    inverse.doors = invert_deltas(delta.doors);
    inverse.elevators = invert_deltas(delta.elevators);
    inverse.stairs = invert_deltas(delta.stairs);
    inverse.exits = invert_deltas(delta.exits);
    inverse.occupants = invert_deltas(delta.occupants);
    inverse.firefighters = invert_deltas(delta.firefighters);
    inverse.commanders = invert_deltas(delta.commanders);
    inverse.sensors = invert_deltas(delta.sensors);
    inverse.zone_conditions = invert_deltas(delta.zone_conditions);
    inverse.hazard_regions = invert_deltas(delta.hazard_regions);

    DeltaMergeResult local;
    const auto res = apply(target, inverse, ConflictResolutionPolicy::LastWriterWins, &local);
    local.rolled_back = true;
    ++local.statistics.rollbacks;
    if (out_details != nullptr) {
        *out_details = local;
    }
    return res;
}

} // namespace firevision::building_state
