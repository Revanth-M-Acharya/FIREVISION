# Phase 2.9.3 — Spatial Acceleration

## Overview

Phase 2.9.3 upgrades `shared/spatial` and `BuildingQueryEngine` (`qnx/building-state`) from interface-only placeholders and linear scans into a complete spatial acceleration subsystem preserving full backwards compatibility and strict unidirectional dependency isolation (`Units -> Geometry -> Domain -> Shared -> Services`).

## Spatial Index Implementations (`shared/spatial`)

Implemented in [spatial_acceleration.hpp](../../shared/spatial/include/firevision/spatial/spatial_acceleration.hpp) and [spatial.cpp](../../shared/spatial/src/spatial.cpp), inheriting directly from the Phase 1.5 abstract interfaces in [spatial.hpp](../../shared/spatial/include/firevision/spatial/spatial.hpp):

- **`ConcreteKDTree<ItemId>` (`KDTree<ItemId>`)**: Balanced median-split 3D tree splitting along the widest bounding axis with branch-and-bound k-NN, AABB region, and Euclidean radius pruning.
- **`ConcreteQuadTree<ItemId>` (`QuadTree<ItemId>`)**: Planar 2D XY hierarchical subdivision retaining full 3D point coordinates for exact multi-floor Z checks and best-first priority-queue k-NN search.
- **`ConcreteOctree<ItemId>` (`Octree<ItemId>`)**: Volumetric 3D 8-octant tree with bounded leaf capacity, AABB bounds pruning, and best-first k-NN search.
- **`ConcreteGridIndex<ItemId>` (`GridIndex<ItemId>`)**: Uniform spatial hash grid over `geometry::GridCoordinate` with cell-bound region traversal and expanding minimum-distance priority cell search for k-NN.
- **`BoundingVolume`**: Combined 3D AABB (`geometry::BoundingBox`) and bounding sphere primitive with `contains`, `intersects`, `intersects_sphere`, `min_distance_squared`, and `merged`.
- **`SpatialCache<Key, Value>`**: Thread-safe bounded LRU cache (`capacity = 512` in `BuildingQueryEngine`) automatically invalidated when `(bsm_version, map_revision)` changes.
- **Automatic Index Selection (`SpatialIndexSelector` & `AdaptiveSpatialIndex<ItemId>`)**:
  - `SpatialWorkloadHint::UniformGrid` → `Grid`
  - `SpatialWorkloadHint::FrequentKNN` → `KDTree`
  - Planar XY datasets (`z_span <= 3.5 m`) → `QuadTree`
  - Multi-floor 3D volumetric datasets (`z_span > 3.5 m`) → `Octree`

## Query Engine Acceleration (`BuildingQueryEngine`)

Implemented in [building_queries.hpp](../../qnx/building-state/include/firevision/building_state/building_queries.hpp) and [building_queries.cpp](../../qnx/building-state/src/building_queries.cpp):

- `sensors_in_box`: Indexed `AdaptiveSpatialIndex::query_region` + `SpatialCache` (replaces brute-force scan).
- `find_sensor`: Hash-indexed lookup on `sensor_idx_by_id`.
- `nearest_sensors`, `nearest_exits`, `nearest_occupants`: Indexed k-NN lookups returning `SpatialQueryMatch<T>` (`item`, `distance_m`, `index_used`).
- `occupants_inside_zone`: Spatial box prefilter over zone 3D bounds combined with polygon interior check on the matching floor.
- `rooms_in_radius`: Indexed room centroid region query padded by `max_room_half_extent + radius`, refined with exact 3D room bounding volume distance.
- `sensors_near_fire`: Iterates active `HazardCategory::Fire` regions (`intensity > 0`), queries nearby candidate sensors via `sensors_index.query_region`, and ranks by exact minimum distance.
- `spatial_statistics`: Reports selected index kinds (`sensors`, `exits`, `occupants`, `rooms`) and `SpatialCacheStatistics`.
