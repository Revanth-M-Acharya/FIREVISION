#include "test_harness.hpp"

#include <memory>
#include <string>

#include "firevision/building_state/building_importer.hpp"
#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/time/time_sync.hpp"

int main() {
    using namespace firevision;
    using namespace firevision::time;
    using namespace firevision::building_state;

    // 1. SimulationClock: deterministic manual stepping
    SimulationClock sim_wall("sim-wall-0", 1000000ULL, ClockDomain::System,
                             ClockSyncStatus::Synchronized);
    SimulationClock sim_mono("sim-mono-0", 500000ULL, ClockDomain::Steady,
                             ClockSyncStatus::Synchronized);
    FV_ASSERT(sim_wall.kind() == ClockKind::Simulation);
    FV_ASSERT(sim_wall.clock_id() == "sim-wall-0");
    FV_ASSERT(sim_wall.now().nanoseconds() == 1000000ULL);
    sim_wall.advance_by(Duration::from_milliseconds(25));
    FV_ASSERT(sim_wall.now().nanoseconds() == 26000000ULL);
    sim_mono.advance_by(Duration::from_milliseconds(25));
    FV_ASSERT(sim_mono.now().nanoseconds() == 25500000ULL);

    // 2. RealClock: explicit initial unsynchronized state (zero assumptions)
    RealClock real_sys("real-wall-0", ClockDomain::System);
    RealClock real_mono("real-mono-0", ClockDomain::Steady);
    FV_ASSERT(real_sys.kind() == ClockKind::Real);
    FV_ASSERT(real_sys.sync_status() == ClockSyncStatus::Unsynchronized);
    FV_ASSERT(real_sys.now().nanoseconds() > 0ULL);
    const Timestamp m1 = real_mono.now();
    const Timestamp m2 = real_mono.now();
    FV_ASSERT(m2.elapsed_since(m1).nanoseconds() >= 0);

    // 3. ReplayClock: seek, rate scaling, pause/resume
    ReplayClock replay("replay-incident-42", 1000000000ULL, 2.0, ClockDomain::System);
    FV_ASSERT(replay.kind() == ClockKind::Replay);
    FV_ASSERT(replay.now().nanoseconds() == 1000000000ULL);
    replay.step_by(Duration::from_milliseconds(10)); // x2.0 -> +20ms
    FV_ASSERT(replay.now().nanoseconds() == 1020000000ULL);
    replay.pause();
    FV_ASSERT(replay.is_paused());
    replay.step_by(Duration::from_milliseconds(50)); // ignored while paused
    FV_ASSERT(replay.now().nanoseconds() == 1020000000ULL);
    replay.resume();
    replay.advance_to(Timestamp(2000000000ULL, ClockDomain::System));
    FV_ASSERT(replay.now().nanoseconds() == 2000000000ULL);
    replay.seek(Timestamp(500000000ULL, ClockDomain::System));
    FV_ASSERT(replay.now().nanoseconds() == 500000000ULL);

    // 4. QnxClock: works on both QNX Neutrino and host fallback explicitly
    QnxClock qnx_clk("qnx-CLOCK_MONOTONIC", ClockDomain::Steady);
    FV_ASSERT(qnx_clk.kind() == ClockKind::Qnx);
    FV_ASSERT(qnx_clk.clock_id() == "qnx-CLOCK_MONOTONIC");
    FV_ASSERT(qnx_clk.now().domain() == ClockDomain::Steady);
#if defined(__QNXNTO__)
    FV_ASSERT(QnxClock::is_native_qnx_kernel_clock());
#else
    FV_ASSERT(!QnxClock::is_native_qnx_kernel_clock());
    FV_ASSERT(qnx_clk.sync_status() == ClockSyncStatus::Unsynchronized);
#endif

    // 5. ClockSynchronizer transitions: Synchronizing -> Synchronized -> Holdover -> Degraded -> Faulted
    ClockSynchronizer syncer(Duration::from_milliseconds(5), Duration::from_milliseconds(200));
    syncer.record_sample(SyncObservation{
        Timestamp(100000000ULL, ClockDomain::System),
        Timestamp(99000000ULL, ClockDomain::System),
        Duration::from_milliseconds(2)});
    FV_ASSERT(syncer.report().status == ClockSyncStatus::Synchronizing);

    syncer.record_sample(SyncObservation{
        Timestamp(200000000ULL, ClockDomain::System),
        Timestamp(199000000ULL, ClockDomain::System),
        Duration::from_milliseconds(2)});
    FV_ASSERT(syncer.report().status == ClockSyncStatus::Synchronized);
    FV_ASSERT(syncer.report().estimated_offset_ns == 1000000);
    FV_ASSERT(syncer.report().sync_confidence >= 0.5);

    const Timestamp adjusted =
        syncer.adjust_to_reference(Timestamp(300000000ULL, ClockDomain::System));
    FV_ASSERT(adjusted.nanoseconds() == 301000000ULL);

    syncer.mark_holdover();
    FV_ASSERT(syncer.report().status == ClockSyncStatus::Holdover);

    syncer.record_sample(SyncObservation{
        Timestamp(450000000ULL, ClockDomain::System),
        Timestamp(400000000ULL, ClockDomain::System),
        Duration::from_milliseconds(4)}); // +50ms > 5ms max_sync_offset -> Degraded
    FV_ASSERT(syncer.report().status == ClockSyncStatus::Degraded);

    syncer.record_sample(SyncObservation{
        Timestamp(900000000ULL, ClockDomain::System),
        Timestamp(500000000ULL, ClockDomain::System),
        Duration::from_milliseconds(4)}); // +400ms > 200ms fault_threshold -> Faulted
    FV_ASSERT(syncer.report().status == ClockSyncStatus::Faulted);
    FV_ASSERT(syncer.report().sync_confidence == 0.0);

    // 6. SynchronizedTimeProvider & WorldStateManager first-class time integration
    syncer.reset();
    syncer.record_sample(SyncObservation{
        Timestamp(100000000ULL, ClockDomain::System),
        Timestamp(100000000ULL, ClockDomain::System),
        Duration::from_milliseconds(1)});
    syncer.record_sample(SyncObservation{
        Timestamp(110000000ULL, ClockDomain::System),
        Timestamp(110000000ULL, ClockDomain::System),
        Duration::from_milliseconds(1)});

    SynchronizedTimeProvider sync_tp(sim_wall, sim_mono, &syncer);
    const std::string fixture_path =
        std::string(FIREVISION_SOURCE_DIR) + "/tests/fixtures/synthetic_building_v1.json";
    const BuildingImporter importer(&sync_tp);
    const auto mgr_res = importer.import_into_world_manager(
        fixture_path, Duration::from_seconds(10), sync_tp, nullptr);
    FV_ASSERT(mgr_res.ok());
    auto& mgr = *mgr_res.value();

    // Update 1: stamped automatically by SynchronizedTimeProvider (sim_wall advanced by 5ms after origin)
    const Timestamp origin = sim_mono.now();
    sim_wall.advance_by(Duration::from_milliseconds(5));
    sim_mono.advance_by(Duration::from_milliseconds(5));

    OccupantDynamicState occ;
    occ.occupant_id = domain::ids::OccupantId(910U);
    occ.floor_id = domain::ids::FloorId(1U);
    occ.zone_id = domain::ids::ZoneId(10U);
    occ.position = geometry::Point3D{3.0, 4.0, 0.5};
    occ.meta.source_id = "fusion-node-1";
    occ.meta.provenance = ProvenanceKind::SyntheticDemo;
    occ.meta.epistemic = EpistemicLabel::Simulated;
    occ.meta.confidence = 0.88;
    occ.meta.event_time = origin;
    occ.meta.receive_time = sim_mono.now();
    occ.meta.evidence_id = 1U;
    FV_ASSERT(mgr.apply_occupant_update(UpdateEnvelope{"fusion-node-1", 101U}, occ).ok());

    const TimeSyncMetadata recorded = mgr.last_update_time();
    FV_ASSERT(recorded.is_valid());
    FV_ASSERT(recorded.clock_id == "sim-wall-0");
    FV_ASSERT(recorded.clock_kind == ClockKind::Simulation);
    FV_ASSERT(recorded.monotonic_time.domain() == ClockDomain::Steady);
    FV_ASSERT(recorded.source == "fusion-node-1");
    FV_ASSERT(recorded.sequence_number == 101U);
    FV_ASSERT(recorded.latency == Duration::from_milliseconds(5));
    FV_ASSERT(recorded.confidence == 0.88);
    FV_ASSERT(recorded.sync_status == ClockSyncStatus::Synchronized);

    // Update 2: explicit TimeSyncMetadata in UpdateEnvelope (e.g. from QnxClock node)
    const TimeSyncMetadata explicit_qnx_sync{
        Timestamp(50000000ULL, ClockDomain::System),
        "qnx-node-3-clock",
        ClockKind::Qnx,
        Timestamp(50000000ULL, ClockDomain::Steady),
        "qnx-sensor-adapter",
        202U,
        Duration::from_milliseconds(2),
        0.95,
        ClockSyncStatus::Synchronized};
    occ.occupant_id = domain::ids::OccupantId(911U);
    FV_ASSERT(mgr.apply_occupant_update(
        UpdateEnvelope{"qnx-sensor-adapter", 202U, explicit_qnx_sync}, occ).ok());

    const WorldStateSnapshot snap = mgr.snapshot();
    FV_ASSERT(snap.last_update_time == explicit_qnx_sync);
    FV_ASSERT(snap.update_time_history.size() == 2U);

    // Update 3: Invalid TimeSyncMetadata fails closed (negative latency & source mismatch)
    TimeSyncMetadata bad_lat = explicit_qnx_sync;
    bad_lat.latency = Duration::from_nanoseconds(-10);
    FV_ASSERT(!mgr.apply_occupant_update(
        UpdateEnvelope{"qnx-sensor-adapter", 203U, bad_lat}, occ).ok());

    TimeSyncMetadata bad_src = explicit_qnx_sync;
    bad_src.source = "wrong-source";
    FV_ASSERT(!mgr.apply_occupant_update(
        UpdateEnvelope{"qnx-sensor-adapter", 204U, bad_src}, occ).ok());

    FV_ASSERT(mgr.bsm_version() == 2U);
    return 0;
}
