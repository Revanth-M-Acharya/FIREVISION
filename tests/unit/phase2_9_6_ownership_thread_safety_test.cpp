#include "test_harness.hpp"

#include <set>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

#include "firevision/building_state/building_importer.hpp"
#include "firevision/building_state/building_queries.hpp"
#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/core/ownership.hpp"
#include "firevision/events/event_bus.hpp"
#include "firevision/logger/logger.hpp"
#include "firevision/services/building_state_service.hpp"
#include "firevision/spatial/spatial_acceleration.hpp"
#include "firevision/time/time_sync.hpp"

// Compile-time enforcement: every mutable manager/owner is non-copyable (exactly one owner).
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::services::BuildingStateService>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::building_state::WorldStateManager>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::building_state::DynamicBuildingStateTracker>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::building_state::SensorRegistry>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::building_state::EnvironmentModelTracker>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::building_state::BuildingQueryEngine>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::events::EventBus>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::events::BoundedEventQueue>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::events::ScopedSubscription>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::spatial::AdaptiveSpatialIndex<std::uint64_t>>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::spatial::SpatialCache<std::string, int>>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::time::SimulationClock>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::time::ReplayClock>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::time::ClockSynchronizer>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::logger::Logger>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::core::ServiceLifecycle>);

namespace {

class TestNoopIpcServer final : public firevision::ipc::IIpcServer {
public:
    firevision::core::Status start(const std::string& /*name*/) override { return firevision::core::Status::success(); }
    firevision::core::Status poll_once(firevision::ipc::RawMessageHandler /*h*/, std::uint32_t /*t*/) override {
        return firevision::core::Status::failure(firevision::core::ErrorCode::Timeout, "empty");
    }
    void stop() noexcept override {}
    bool is_active() const noexcept override { return true; }
};

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::building_state;

    // 1. Canonical Ownership Contract Catalog Completeness
    const auto& catalog = core::canonical_ownership_catalog();
    FV_ASSERT(catalog.size() >= 15U);
    std::set<std::string> names;
    for (const auto& entry : catalog) {
        FV_ASSERT(entry.is_complete());
        FV_ASSERT(names.insert(entry.component_name).second);
    }

    // 2. Concurrent readers on a shared const AdaptiveSpatialIndex (build_mutex_ safety)
    spatial::AdaptiveSpatialIndex<std::uint64_t> adaptive_idx(spatial::SpatialWorkloadHint::Balanced);
    for (std::uint64_t i = 1U; i <= 50U; ++i) {
        adaptive_idx.insert(i, {static_cast<double>(i), 2.0, static_cast<double>(i % 5U) * 3.0});
    }
    std::vector<std::thread> idx_readers;
    for (int t = 0; t < 4; ++t) {
        idx_readers.emplace_back([&]() {
            for (int q = 0; q < 20; ++q) {
                const auto knn = adaptive_idx.find_nearest({10.0, 2.0, 3.0}, 3U);
                FV_ASSERT(knn.size() == 3U);
                FV_ASSERT(adaptive_idx.selected_kind() == spatial::SpatialIndexKind::Octree);
            }
        });
    }
    for (auto& th : idx_readers) {
        th.join();
    }

    // 3. Concurrent writers + readers + BuildingStateService + BuildingQueryEngine
    const std::string fixture_path =
        std::string(FIREVISION_SOURCE_DIR) + "/tests/fixtures/synthetic_building_v1.json";
    const time::DefaultTimeProvider tp;
    const BuildingImporter importer(&tp);
    const auto imp_res = importer.import_json_file(fixture_path);
    FV_ASSERT(imp_res.success && imp_res.digital_model.has_value());

    services::BuildingStateService svc;
    const std::string dev_cfg = std::string(FIREVISION_SOURCE_DIR) + "/config/development.conf";
    FV_ASSERT(svc.start(dev_cfg, std::make_unique<TestNoopIpcServer>()).ok());
    FV_ASSERT(svc.load_static_model(imp_res.digital_model->model()).ok());

    auto* mgr = svc.world_manager();
    FV_ASSERT(mgr != nullptr);

    const auto now = tp.steady_clock().now();
    const DynamicObservationMeta meta{
        "mt-writer", ProvenanceKind::SyntheticDemo, EpistemicLabel::Known, 0.9, now, now, 1U};

    // Multi-thread concurrent writes to WorldStateManager + concurrent service snapshots & spatial queries
    std::vector<std::thread> workers;
    for (int w = 0; w < 2; ++w) {
        workers.emplace_back([&, w]() {
            const std::string src = "writer-" + std::to_string(w);
            for (std::uint64_t i = 1U; i <= 50U; ++i) {
                const std::uint64_t oid = static_cast<std::uint64_t>(w * 100) + i;
                OccupantDynamicState occ{domain::ids::OccupantId(oid), domain::ids::FloorId(1U),
                                         domain::ids::ZoneId(10U),
                                         {static_cast<double>(i % 10U), 4.0, 0.5}, 1U, false, meta};
                FV_ASSERT(mgr->apply_occupant_update(UpdateEnvelope{src, i}, occ).ok());
            }
        });
    }
    for (int r = 0; r < 4; ++r) {
        workers.emplace_back([&]() {
            for (int k = 0; k < 25; ++k) {
                const auto snap_res = svc.current_snapshot();
                FV_ASSERT(snap_res.ok());
                const auto st_copy = svc.state_snapshot();
                FV_ASSERT(st_copy.initialized);
                const BuildingQueryEngine qe(imp_res.digital_model.value(), snap_res.value());
                const auto res = qe.rooms_in_radius({5.0, 5.0, 1.0}, units::Distance(5.0));
                FV_ASSERT(res.ok());
            }
        });
    }
    for (auto& th : workers) {
        th.join();
    }

    FV_ASSERT(mgr->bsm_version() == 100U);
    FV_ASSERT(mgr->snapshot().dynamic_state.occupants.size() == 100U);
    svc.stop();
    FV_ASSERT(svc.world_manager() == nullptr);

    return 0;
}
