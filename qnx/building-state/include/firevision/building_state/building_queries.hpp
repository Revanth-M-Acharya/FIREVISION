#ifndef FIREVISION_BUILDING_STATE_BUILDING_QUERIES_HPP
#define FIREVISION_BUILDING_STATE_BUILDING_QUERIES_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/core/status.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/spatial/spatial.hpp"
#include "firevision/spatial/spatial_acceleration.hpp"
#include "firevision/units/units.hpp"

namespace firevision::building_state {

inline constexpr std::size_t kDefaultMaxQueryResults = 256U;
inline constexpr std::size_t kMaxQueryResultLimit = 4096U;

struct QueryOptions {
    std::size_t max_results{kDefaultMaxQueryResults};
    std::uint64_t expected_min_bsm_version{0U};
};

template <typename T>
struct QueryResultItem {
    std::uint64_t bsm_version{0U};
    std::uint64_t map_revision{0U};
    bool snapshot_degraded{false};
    T value{};
};

template <typename T>
struct BoundedQueryList {
    std::uint64_t bsm_version{0U};
    std::uint64_t map_revision{0U};
    bool snapshot_degraded{false};
    bool truncated{false};
    std::size_t total_matches{0U};
    std::vector<T> items{};
};

struct AdjacentSpaceInfo {
    BuildingGraphNode neighbor{};
    BuildingGraphEdge via_edge{};
};

template <typename T>
struct SpatialQueryMatch {
    T item{};
    double distance_m{0.0};
    spatial::SpatialIndexKind index_used{spatial::SpatialIndexKind::KDTree};
};

struct BuildingSpatialIndexStats {
    spatial::SpatialIndexKind sensors_index{spatial::SpatialIndexKind::KDTree};
    spatial::SpatialIndexKind exits_index{spatial::SpatialIndexKind::KDTree};
    spatial::SpatialIndexKind occupants_index{spatial::SpatialIndexKind::Octree};
    spatial::SpatialIndexKind rooms_index{spatial::SpatialIndexKind::Octree};
    spatial::SpatialCacheStatistics cache{};
};

/**
 * @brief Bounded, deterministic, strictly read-only query facade over an immutable BSM snapshot.
 * @note Uses automatic spatial index selection (KDTree, QuadTree, Octree, GridIndex) and
 *       versioned SpatialCache in Phase 2.9.3; contains no routing or mutation.
 */
class BuildingQueryEngine {
public:
    BuildingQueryEngine(const StaticBuildingDigitalModel& static_dm,
                        const WorldStateSnapshot& snapshot) noexcept;
    ~BuildingQueryEngine() noexcept;

    BuildingQueryEngine(const BuildingQueryEngine&) = delete;
    BuildingQueryEngine& operator=(const BuildingQueryEngine&) = delete;

    // Single-entity lookups by stable ID
    [[nodiscard]] core::Result<QueryResultItem<FloorModel>> find_floor(
        domain::ids::FloorId id, const QueryOptions& opts = {}) const;
    [[nodiscard]] core::Result<QueryResultItem<RoomModel>> find_room(
        domain::ids::RoomId id, const QueryOptions& opts = {}) const;
    [[nodiscard]] core::Result<QueryResultItem<ZoneModel>> find_zone(
        domain::ids::ZoneId id, const QueryOptions& opts = {}) const;
    [[nodiscard]] core::Result<QueryResultItem<DoorDynamicState>> find_door_state(
        DoorId id, const QueryOptions& opts = {}) const;
    [[nodiscard]] core::Result<QueryResultItem<ExitDynamicState>> find_exit_state(
        domain::ids::ExitId id, const QueryOptions& opts = {}) const;
    [[nodiscard]] core::Result<QueryResultItem<SensorRegistrationRecord>> find_sensor(
        domain::ids::SensorId id, const QueryOptions& opts = {}) const;
    [[nodiscard]] core::Result<QueryResultItem<EnvironmentalZoneCondition>> find_zone_condition(
        domain::ids::ZoneId id, const QueryOptions& opts = {}) const;
    [[nodiscard]] core::Result<QueryResultItem<HazardRegion>> find_hazard(
        domain::ids::HazardId id, const QueryOptions& opts = {}) const;

    // Bounded containment / relationship queries (deterministically sorted by ID)
    [[nodiscard]] core::Result<BoundedQueryList<RoomModel>> rooms_on_floor(
        domain::ids::FloorId floor_id, const QueryOptions& opts = {}) const;
    [[nodiscard]] core::Result<BoundedQueryList<ZoneModel>> zones_on_floor(
        domain::ids::FloorId floor_id, const QueryOptions& opts = {}) const;
    [[nodiscard]] core::Result<BoundedQueryList<RoomModel>> rooms_in_zone(
        domain::ids::ZoneId zone_id, const QueryOptions& opts = {}) const;
    [[nodiscard]] core::Result<BoundedQueryList<SensorRegistrationRecord>> sensors_in_zone(
        domain::ids::ZoneId zone_id, const QueryOptions& opts = {}) const;
    [[nodiscard]] core::Result<BoundedQueryList<HazardRegion>> hazards_on_floor(
        domain::ids::FloorId floor_id, const QueryOptions& opts = {}) const;
    [[nodiscard]] core::Result<BoundedQueryList<OccupantDynamicState>> occupants_in_zone(
        domain::ids::ZoneId zone_id, const QueryOptions& opts = {}) const;
    [[nodiscard]] core::Result<BoundedQueryList<FirefighterDynamicState>> firefighters_on_floor(
        domain::ids::FloorId floor_id, const QueryOptions& opts = {}) const;

    // Infrastructure topological adjacency (direct neighbors in BuildingGraph only, no routing)
    [[nodiscard]] core::Result<BoundedQueryList<AdjacentSpaceInfo>> adjacent_spaces(
        SpaceRef space, domain::ids::FloorId floor_id, const QueryOptions& opts = {}) const;

    // Accelerated spatial queries (Phase 2.9.3: automatic spatial index + cache, zero brute force)
    [[nodiscard]] core::Result<BoundedQueryList<SensorRegistrationRecord>> sensors_in_box(
        const geometry::BoundingBox& box, const QueryOptions& opts = {}) const;

    [[nodiscard]] core::Result<BoundedQueryList<SpatialQueryMatch<SensorRegistrationRecord>>>
    nearest_sensors(const geometry::Point3D& target,
                    std::size_t k,
                    const QueryOptions& opts = {}) const;

    [[nodiscard]] core::Result<BoundedQueryList<SpatialQueryMatch<ExitModel>>>
    nearest_exits(const geometry::Point3D& target,
                  std::size_t k,
                  const QueryOptions& opts = {}) const;

    [[nodiscard]] core::Result<BoundedQueryList<SpatialQueryMatch<OccupantDynamicState>>>
    nearest_occupants(const geometry::Point3D& target,
                      std::size_t k,
                      const QueryOptions& opts = {}) const;

    [[nodiscard]] core::Result<BoundedQueryList<OccupantDynamicState>>
    occupants_inside_zone(domain::ids::ZoneId zone_id, const QueryOptions& opts = {}) const;

    [[nodiscard]] core::Result<BoundedQueryList<SpatialQueryMatch<RoomModel>>>
    rooms_in_radius(const geometry::Point3D& center,
                    units::Distance radius,
                    const QueryOptions& opts = {}) const;

    [[nodiscard]] core::Result<BoundedQueryList<SpatialQueryMatch<SensorRegistrationRecord>>>
    sensors_near_fire(units::Distance radius, const QueryOptions& opts = {}) const;

    [[nodiscard]] BuildingSpatialIndexStats spatial_statistics() const;

private:
    struct SpatialAccelState;

    void ensure_accel_built() const;
    core::Status validate_options(const QueryOptions& opts) const;

    template <typename T>
    QueryResultItem<T> wrap_item(T val) const {
        return QueryResultItem<T>{snapshot_.bsm_version, snapshot_.map_revision,
                                  snapshot_.degraded, std::move(val)};
    }

    template <typename T>
    BoundedQueryList<T> finalize_list(std::vector<T> matched, const QueryOptions& opts) const {
        BoundedQueryList<T> out;
        out.bsm_version = snapshot_.bsm_version;
        out.map_revision = snapshot_.map_revision;
        out.snapshot_degraded = snapshot_.degraded;
        out.total_matches = matched.size();
        if (matched.size() > opts.max_results) {
            out.truncated = true;
            matched.resize(opts.max_results);
        }
        out.items = std::move(matched);
        return out;
    }

    const StaticBuildingDigitalModel& static_dm_;
    const WorldStateSnapshot& snapshot_;
    mutable std::unique_ptr<SpatialAccelState> accel_{};
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_BUILDING_QUERIES_HPP
