#include "test_harness.hpp"

#include <memory>
#include <string>
#include <vector>

#include "firevision/building_state/building_importer.hpp"
#include "firevision/building_state/delta_engine.hpp"
#include "firevision/building_state/world_state_manager.hpp"

int main() {
    using namespace firevision;
    using namespace firevision::building_state;

    const time::DefaultTimeProvider tp;
    const std::string fixture_path =
        std::string(FIREVISION_SOURCE_DIR) + "/tests/fixtures/synthetic_building_v1.json";
    const BuildingImporter importer(&tp);
    const auto mgr_res = importer.import_into_world_manager(
        fixture_path, time::Duration::from_seconds(10), tp, nullptr);
    FV_ASSERT(mgr_res.ok());
    auto& mgr = *mgr_res.value();

    const auto t0 = tp.steady_clock().now();
    const DynamicObservationMeta m0{
        "delta-src", ProvenanceKind::SyntheticDemo, EpistemicLabel::Known, 0.9, t0, t0, 1U};

    // Seed baseline: 5 occupants + 1 door (id 601 exists in synthetic_building_v1.json)
    std::uint64_t seq = 1U;
    for (std::uint64_t oid = 100U; oid <= 104U; ++oid) {
        OccupantDynamicState occ{domain::ids::OccupantId(oid), domain::ids::FloorId(1U),
                                 domain::ids::ZoneId(10U), {2.0, 2.0, 0.5}, 1U, false, m0};
        FV_ASSERT(mgr.apply_occupant_update(UpdateEnvelope{"delta-src", seq++}, occ).ok());
    }
    FV_ASSERT(mgr.apply_door_update(
        UpdateEnvelope{"delta-src", seq++},
        DoorDynamicState{DoorId(601U), DoorDynamicStatus::Closed, m0}).ok());

    const WorldStateSnapshot snap_base = mgr.snapshot_at(t0);
    const std::uint64_t v_base = snap_base.bsm_version;

    // 1. Apply incremental changes: update occupant 100, keep 101..104 unchanged, insert sensor 10, insert exit 501
    OccupantDynamicState occ100_moved{domain::ids::OccupantId(100U), domain::ids::FloorId(1U),
                                      domain::ids::ZoneId(10U), {8.0, 6.0, 0.5}, 1U, false, m0};
    FV_ASSERT(mgr.apply_occupant_update(UpdateEnvelope{"delta-src", seq++}, occ100_moved).ok());

    SensorRegistrationRecord sen10;
    sen10.id = domain::ids::SensorId(10U);
    sen10.type = SensorType::TemperatureSensor;
    sen10.floor_id = domain::ids::FloorId(1U);
    sen10.zone_id = domain::ids::ZoneId(10U);
    sen10.position = {4.0, 5.0, 1.5};
    sen10.source_id = "sen-10";
    sen10.provenance = ProvenanceKind::SyntheticDemo;
    sen10.health = SensorHealthStatus::Online;
    sen10.calibration = CalibrationMetadata{"v1", t0, t0, 1.0, 0.0, true};
    sen10.max_reading_age = time::Duration::from_seconds(10);
    FV_ASSERT(mgr.register_sensor(UpdateEnvelope{"delta-src", seq++}, sen10).ok());

    const WorldStateSnapshot snap_target = mgr.snapshot_at(t0);

    // 2. DeltaEncoder: only changed objects are stored (1 occupant update + 1 sensor insert, 101..104 omitted)
    const DeltaEncoder encoder;
    DeltaStatistics diff_stats;
    BuildingStateDelta delta = encoder.compute_delta(snap_base, snap_target, &diff_stats);
    FV_ASSERT(!delta.is_noop());
    FV_ASSERT(delta.base_version == v_base);
    FV_ASSERT(delta.target_version == snap_target.bsm_version);
    FV_ASSERT(delta.occupants.size() == 1U);
    FV_ASSERT(delta.occupants[0].op == DeltaOp::Update);
    FV_ASSERT(delta.occupants[0].entity_id == 100U);
    FV_ASSERT(delta.occupants[0].before.has_value());
    FV_ASSERT(delta.occupants[0].after.has_value());
    FV_ASSERT(delta.sensors.size() == 1U);
    FV_ASSERT(delta.sensors[0].op == DeltaOp::Insert);
    FV_ASSERT(diff_stats.inserts == 1U);
    FV_ASSERT(diff_stats.updates == 1U);
    FV_ASSERT(diff_stats.deletes == 0U);
    FV_ASSERT(diff_stats.noops >= 5U);

    // Synthesize a delete on occupant 104 to verify Delete + Rollback roundtrip
    WorldStateSnapshot snap_deleted = snap_target;
    snap_deleted.bsm_version = snap_target.bsm_version + 1U;
    const std::size_t orig_occ_count = snap_deleted.dynamic_state.occupants.size();
    FV_ASSERT(orig_occ_count == 5U);
    snap_deleted.dynamic_state.occupants.pop_back();
    DeltaStatistics del_stats;
    const BuildingStateDelta del_delta = encoder.compute_delta(snap_target, snap_deleted, &del_stats);
    FV_ASSERT(del_stats.deletes == 1U);
    FV_ASSERT(del_delta.occupants.size() == 1U);
    FV_ASSERT(del_delta.occupants[0].op == DeltaOp::Delete);

    // No-op check
    DeltaStatistics noop_stats;
    const BuildingStateDelta noop_d = encoder.compute_delta(snap_base, snap_base, &noop_stats);
    FV_ASSERT(noop_d.is_noop());
    FV_ASSERT(noop_stats.total_changed() == 0U);

    // 3. DeltaValidator + Binary encode / decode + tamper detection
    const DeltaValidator validator;
    FV_ASSERT(validator.validate(delta).valid);
    const std::vector<std::uint8_t> bytes = encoder.serialize_bytes(delta);
    FV_ASSERT(!bytes.empty());

    const DeltaDecoder decoder;
    const auto dec_res = decoder.decode_delta(bytes);
    FV_ASSERT(dec_res.ok());
    FV_ASSERT(dec_res.value() == delta);

    std::vector<std::uint8_t> tampered = bytes;
    tampered[tampered.size() / 2U] ^= 0xFFU;
    FV_ASSERT(!decoder.decode_delta(tampered).ok());

    BuildingStateDelta bad_delta = delta;
    bad_delta.occupants[0].op = DeltaOp::Insert; // Insert with non-nullopt before -> invalid!
    FV_ASSERT(!validator.validate(bad_delta).valid);

    // 4. DeltaMerger apply + Conflict detection + Rollback
    const DeltaMerger merger;
    DeltaMergeResult merge_info;
    const auto merged_ok = merger.apply(snap_base, dec_res.value(),
                                        ConflictResolutionPolicy::FailOnConflict, &merge_info);
    FV_ASSERT(merged_ok.ok());
    FV_ASSERT(!merge_info.rolled_back);
    FV_ASSERT(merged_ok.value().bsm_version == snap_target.bsm_version);
    FV_ASSERT(merged_ok.value().sensors.size() == 1U);

    // Apply delete then rollback back to snap_target
    const auto deleted_res = merger.apply(merged_ok.value(), del_delta);
    FV_ASSERT(deleted_res.ok());
    FV_ASSERT(deleted_res.value().dynamic_state.occupants.size() == 4U);

    DeltaMergeResult rb_info;
    const auto rolled_res = merger.rollback(deleted_res.value(), del_delta, &rb_info);
    FV_ASSERT(rolled_res.ok());
    FV_ASSERT(rb_info.rolled_back);
    FV_ASSERT(rolled_res.value().dynamic_state.occupants.size() == 5U);
    FV_ASSERT(rolled_res.value().bsm_version == snap_target.bsm_version);

    // Version & state conflict under FailOnConflict -> atomic rollback
    WorldStateSnapshot diverged = snap_base;
    diverged.bsm_version = snap_base.bsm_version + 99U;
    DeltaMergeResult conflict_info;
    const auto conflict_fail = merger.apply(
        diverged, dec_res.value(), ConflictResolutionPolicy::FailOnConflict, &conflict_info);
    FV_ASSERT(!conflict_fail.ok());
    FV_ASSERT(conflict_info.rolled_back);
    FV_ASSERT(conflict_info.statistics.conflicts >= 1U);

    // 5. WorldStateManager supports BOTH Full Snapshot AND Delta Snapshot
    const auto mgr_delta_res = mgr.delta_snapshot(v_base);
    FV_ASSERT(mgr_delta_res.ok());
    FV_ASSERT(mgr_delta_res.value().base_version == v_base);
    FV_ASSERT(mgr_delta_res.value().target_version == mgr.bsm_version());
    FV_ASSERT(mgr_delta_res.value().occupants.size() == 1U);
    FV_ASSERT(mgr_delta_res.value().sensors.size() == 1U);

    const auto mgr_noop_res = mgr.delta_snapshot(mgr.bsm_version());
    FV_ASSERT(mgr_noop_res.ok() && mgr_noop_res.value().is_noop());

    const BuildingStateDelta since_delta = mgr.capture_delta_since(snap_base);
    FV_ASSERT(since_delta.occupants.size() == 1U);
    FV_ASSERT(since_delta.sensors.size() == 1U);

    // Rollback & re-apply through WorldStateManager directly
    const BuildingStateDelta full_since_base = mgr_delta_res.value();
    FV_ASSERT(mgr.rollback_delta(full_since_base).ok());
    FV_ASSERT(mgr.bsm_version() == v_base);
    FV_ASSERT(mgr.snapshot().sensors.empty());

    FV_ASSERT(mgr.apply_delta(full_since_base).ok());
    FV_ASSERT(mgr.bsm_version() == snap_target.bsm_version);
    FV_ASSERT(mgr.snapshot().sensors.size() == 1U);
    FV_ASSERT(mgr.delta_statistics().rollbacks >= 1U);

    return 0;
}
