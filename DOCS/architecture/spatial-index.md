# Spatial Index & Accelerated Query Guide

**Modules:** `shared/spatial` (`firevision_spatial`), `qnx/building-state` (`BuildingQueryEngine`)  
**Headers:** [spatial_acceleration.hpp](../../shared/spatial/include/firevision/spatial/spatial_acceleration.hpp), [building_queries.hpp](../../qnx/building-state/include/firevision/building_state/building_queries.hpp)  
**Implementations:** [spatial.cpp](../../shared/spatial/src/spatial.cpp), [building_queries.cpp](../../qnx/building-state/src/building_queries.cpp)

## 1. Index Structures Implemented

All concrete indices inherit from the frozen Phase 1.5 interfaces in [spatial.hpp](../../shared/spatial/include/firevision/spatial/spatial.hpp):

| Class | Base Interface | Best Workload | Mechanism |
|---|---|---|---|
| `ConcreteKDTree<ItemId>` | `KDTree<ItemId>` | General 3D k-NN & sparse queries | Balanced median-split 3D tree along widest axis; branch-and-bound distance pruning |
| `ConcreteQuadTree<ItemId>` | `QuadTree<ItemId>` | Single-floor / planar layouts (`z_span <= 3.5 m`) | Planar 2D XY 4-way subdivision (`kLeafCapacity = 8U`, `kMaxDepth = 12U`) retaining full 3D Z coords |
| `ConcreteOctree<ItemId>` | `Octree<ItemId>` | Multi-floor volumetric layouts (`z_span > 3.5 m`) | 3D 8-octant hierarchy (`kLeafCapacity = 8U`, `kMaxDepth = 10U`) with AABB bounds pruning |
| `ConcreteGridIndex<ItemId>` | `GridIndex<ItemId>` | Uniform density queries | Hash grid over `geometry::GridCoordinate` with expanding ring traversal for k-NN |
| `BoundingVolume` | Value primitive | Exact volume containment / bounds checks | Combined 3D AABB (`geometry::BoundingBox`) and sphere (`min_distance_squared`, `intersects`, `merged`) |
| `SpatialCache<Key, Value>` | Utility cache | Repeat queries per snapshot revision | Mutex-guarded bounded LRU cache (`capacity = 512` in `BuildingQueryEngine`) invalidated on `(bsm_version, map_revision)` |

## 2. Automatic Index Selection (`SpatialIndexSelector`)

`AdaptiveSpatialIndex<ItemId>` profiles dataset cardinality, 3D bounding extent, and `SpatialWorkloadHint` automatically via `SpatialIndexSelector`:

```mermaid
flowchart TD
  Profile["SpatialDatasetProfile\n(item_count, bounds, workload_hint)"] --> HintGrid{"hint == UniformGrid?"}
  HintGrid -- Yes --> Grid["ConcreteGridIndex"]
  HintGrid -- No --> HintKNN{"hint == FrequentKNN?"}
  HintKNN -- Yes --> KD["ConcreteKDTree"]
  HintKNN -- No --> Span{"bounds z_span <= 3.5 m?"}
  Span -- Yes --> Quad["ConcreteQuadTree"]
  Span -- No --> Oct["ConcreteOctree"]
```

Lazy index construction in `AdaptiveSpatialIndex::ensure_built()` acquires `build_mutex_`, constructs the chosen index once, and releases the lock before queries execute.

## 3. Accelerated Queries in `BuildingQueryEngine`

`BuildingQueryEngine` owns exclusive `std::unique_ptr<SpatialAccelState>` (initialized lazily on first query via `std::call_once`) and replaces brute-force scans with indexed lookups:

- **`nearest_sensors(point, k)`**, **`nearest_exits(point, k)`**, **`nearest_occupants(point, k)`**: Return `BoundedQueryList<SpatialQueryMatch<T>>` with exact `distance_m` and `SpatialIndexKind index_used`.
- **`sensors_in_box(box)`**: Queries `sensors_index.query_region` backed by `SpatialCache` keyed by quantized bounds.
- **`find_sensor(id)`**: O(1) average hash index lookup via `sensor_idx_by_id`.
- **`occupants_inside_zone(zone_id)`**: 3D spatial box prefilter over zone AABB combined with floor matching and exact polygon inclusion test.
- **`rooms_in_radius(center, radius)`**: Indexed room centroid region query expanded by `max_room_half_extent + radius`, refined by exact 3D room bounding volume distance.
- **`sensors_near_fire(max_distance)`**: Enumerates active `HazardCategory::Fire` regions (`intensity > 0`), queries candidate sensors via `sensors_index.query_region`, and ranks by minimum 3D distance.
- **`spatial_statistics()`**: Exposes `BuildingSpatialIndexStats` (selected indices per layer + `SpatialCacheStatistics` hits/misses/evictions).
