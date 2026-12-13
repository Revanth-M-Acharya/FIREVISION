import { memo, useEffect, useMemo } from 'react';
import * as THREE from 'three';
import { getSharedBuildingMaterials } from '../../materials/buildingMaterials';
import { useUiStore } from '../../state/useUiStore';
import type { BuildingModel } from '../../types/snapshot';
import { buildExtrudedRoomPerimeterGeometry, buildPolygonShapeGeometry } from '../geometryPool';

interface ProceduralBuildingProps {
  readonly building: BuildingModel;
  readonly selectedFloorId: number;
  readonly selectedRoomId: number | null;
  readonly floorIsolationOnly: boolean;
  readonly showZones: boolean;
  readonly onSelectFloor: (floorId: number) => void;
  readonly onSelectRoom: (roomId: number, floorId: number) => void;
}

export const ProceduralBuilding = memo(function ProceduralBuilding({
  building,
  selectedFloorId,
  selectedRoomId,
  floorIsolationOnly,
  showZones,
  onSelectFloor,
  onSelectRoom
}: ProceduralBuildingProps) {
  const mats = useMemo(() => getSharedBuildingMaterials(), []);
  const setHoveredObject = useUiStore((s) => s.setHoveredObject);

  const floorElevationMap = useMemo(() => {
    const map = new Map<number, number>();
    for (const f of building.floors) {
      map.set(f.id, f.elevationM);
    }
    return map;
  }, [building.floors]);

  const visibleFloors = useMemo(
    () =>
      floorIsolationOnly
        ? building.floors.filter((f) => f.id === selectedFloorId)
        : building.floors,
    [building.floors, floorIsolationOnly, selectedFloorId]
  );

  const visibleFloorSet = useMemo(() => new Set(visibleFloors.map((f) => f.id)), [visibleFloors]);

  const roomGeometries = useMemo(() => {
    return building.rooms.map((room) => {
      const floorGeo = buildPolygonShapeGeometry(room.boundary);
      const wallGeo = buildExtrudedRoomPerimeterGeometry(room.boundary, room.ceilingHeightM, 0.16);
      const edgeGeo = new THREE.EdgesGeometry(wallGeo);
      return { room, floorGeo, wallGeo, edgeGeo };
    });
  }, [building.rooms]);

  const zoneGeometries = useMemo(() => {
    return building.zones.map((zone) => {
      const shapeGeo = buildPolygonShapeGeometry(zone.boundary);
      const edgesGeo = new THREE.EdgesGeometry(shapeGeo);
      return { zone, shapeGeo, edgesGeo };
    });
  }, [building.zones]);

  useEffect(() => {
    return () => {
      for (const item of roomGeometries) {
        item.floorGeo.dispose();
        item.wallGeo.dispose();
        item.edgeGeo.dispose();
      }
      for (const z of zoneGeometries) {
        z.shapeGeo.dispose();
        z.edgesGeo.dispose();
      }
    };
  }, [roomGeometries, zoneGeometries]);

  return (
    <group name="procedural-building">
      {/* Floor Plates */}
      {visibleFloors.map((floor) => {
        const selected = floor.id === selectedFloorId;
        const cx = floor.footprint.x + floor.footprint.widthM / 2;
        const cz = floor.footprint.y + floor.footprint.heightM / 2;
        return (
          <group key={floor.id} position={[cx, floor.elevationM - 0.12, cz]}>
            <mesh
              material={selected ? mats.floorSelected : mats.floorDefault}
              receiveShadow
              onClick={(e) => {
                e.stopPropagation();
                onSelectFloor(floor.id);
              }}
            >
              <boxGeometry args={[floor.footprint.widthM, 0.22, floor.footprint.heightM]} />
            </mesh>
            {/* Perimeter structural steel fascia trim */}
            <mesh position={[0, 0.02, 0]} material={mats.columnMat}>
              <boxGeometry
                args={[floor.footprint.widthM + 0.14, 0.08, floor.footprint.heightM + 0.14]}
              />
            </mesh>
            {/* Structural Concrete Columns along floor grid bays */}
            {[-floor.footprint.widthM * 0.46, 0, floor.footprint.widthM * 0.46].map((colX) =>
              [-floor.footprint.heightM * 0.45, floor.footprint.heightM * 0.45].map((colZ) => (
                <mesh
                  key={`col-${floor.id}-${colX}-${colZ}`}
                  position={[colX, floor.heightM / 2 + 0.11, colZ]}
                  material={mats.columnMat}
                  castShadow
                  receiveShadow
                >
                  <boxGeometry args={[0.42, floor.heightM, 0.42]} />
                </mesh>
              ))
            )}
          </group>
        );
      })}

      {/* Rooms (ShapeGeometry floor pad + ExtrudeGeometry perimeter walls + EdgesGeometry) */}
      {roomGeometries.map(({ room, floorGeo, wallGeo, edgeGeo }) => {
        if (!visibleFloorSet.has(room.floorId)) {
          return null;
        }
        const yBase = floorElevationMap.get(room.floorId) ?? 0;
        const isSelected = room.id === selectedRoomId;
        return (
          <group key={room.id} position={[0, yBase, 0]}>
            <mesh
              geometry={floorGeo}
              material={isSelected ? mats.roomHighlighted : mats.corridorMat}
              position={[0, 0.03, 0]}
              onClick={(e) => {
                e.stopPropagation();
                onSelectRoom(room.id, room.floorId);
              }}
              onPointerOver={(e) => {
                e.stopPropagation();
                setHoveredObject({
                  label: room.label,
                  category: `Department • ${room.type}`,
                  detail: `Floor #${room.floorId} • Ceiling ${room.ceilingHeightM}m`
                });
              }}
              onPointerOut={(e) => {
                e.stopPropagation();
                setHoveredObject(null);
              }}
            />
            <mesh geometry={wallGeo} material={mats.wallDefault} />
            <lineSegments geometry={edgeGeo} material={mats.edgeOutlineMat} />
          </group>
        );
      })}

      {/* Zones & Boundaries */}
      {showZones &&
        zoneGeometries.map(({ zone, edgesGeo }) => {
          if (!visibleFloorSet.has(zone.floorId)) {
            return null;
          }
          const yBase = floorElevationMap.get(zone.floorId) ?? 0;
          return (
            <lineSegments key={zone.id} geometry={edgesGeo} position={[0, yBase + 0.08, 0]}>
              <lineBasicMaterial color={zone.isolated ? '#43A047' : '#FFB300'} />
            </lineSegments>
          );
        })}

      {/* Corridors / Hallways */}
      {building.corridors.map((corr) => {
        if (!visibleFloorSet.has(corr.floorId)) {
          return null;
        }
        const len = Math.hypot(corr.end.x - corr.start.x, corr.end.z - corr.start.z);
        const mx = (corr.start.x + corr.end.x) / 2;
        const mz = (corr.start.z + corr.end.z) / 2;
        return (
          <mesh key={corr.id} position={[mx, corr.start.y + 0.04, mz]} material={mats.corridorMat}>
            <boxGeometry args={[Math.max(1, len), 0.08, corr.widthM]} />
          </mesh>
        );
      })}

      {/* Doors */}
      {building.doors.map((door) => {
        if (!visibleFloorSet.has(door.floorId)) {
          return null;
        }
        return (
          <mesh
            key={door.id}
            position={[door.position.x, door.position.y + door.heightM / 2, door.position.z]}
            rotation={[0, door.rotationY + (door.open ? 0.85 : 0), 0]}
            material={door.open ? mats.doorOpenMat : mats.doorFireMat}
            onPointerOver={(e) => {
              e.stopPropagation();
              setHoveredObject({
                label: door.fireRated ? `Fire-Rated Door #${door.id}` : `Door #${door.id}`,
                category: door.open ? 'Status: Open' : 'Status: Closed',
                detail: `Width ${door.widthM}m • Floor #${door.floorId}`
              });
            }}
            onPointerOut={(e) => {
              e.stopPropagation();
              setHoveredObject(null);
            }}
          >
            <boxGeometry args={[0.14, door.heightM, door.widthM]} />
          </mesh>
        );
      })}

      {/* Windows */}
      {building.windows.map((win) => {
        if (!visibleFloorSet.has(win.floorId)) {
          return null;
        }
        return (
          <mesh
            key={win.id}
            position={[win.position.x, win.position.y + 1.4, win.position.z]}
            rotation={[0, win.rotationY, 0]}
            material={win.breached ? mats.windowBreachedMat : mats.windowGlassMat}
          >
            <boxGeometry args={[0.1, win.heightM, win.widthM]} />
          </mesh>
        );
      })}

      {/* Staircases */}
      {building.staircases.map((stair) => (
        <group key={stair.id}>
          {building.floors.map((fl) => {
            if (!stair.connectedFloors.includes(fl.id) || !visibleFloorSet.has(fl.id)) {
              return null;
            }
            return (
              <group
                key={`${stair.id}-${fl.id}`}
                position={[stair.position.x, fl.elevationM, stair.position.y]}
                onPointerOver={(e) => {
                  e.stopPropagation();
                  setHoveredObject({
                    label: stair.label,
                    category: stair.enclosed ? 'Enclosed Stairwell' : 'Exterior Fire Escape',
                    detail: `Serves ${stair.connectedFloors.length} levels`
                  });
                }}
                onPointerOut={(e) => {
                  e.stopPropagation();
                  setHoveredObject(null);
                }}
              >
                <mesh position={[0, fl.heightM / 2, 0]} material={mats.stairMat} castShadow>
                  <boxGeometry args={[stair.widthM, fl.heightM, stair.widthM]} />
                </mesh>
                {/* Brushed Steel Handrails along Stair Perimeter */}
                <mesh
                  position={[stair.widthM / 2 + 0.06, fl.heightM * 0.68, 0]}
                  material={mats.steelRailingMat}
                >
                  <boxGeometry args={[0.06, 0.06, stair.widthM]} />
                </mesh>
                <mesh
                  position={[-stair.widthM / 2 - 0.06, fl.heightM * 0.68, 0]}
                  material={mats.steelRailingMat}
                >
                  <boxGeometry args={[0.06, 0.06, stair.widthM]} />
                </mesh>
              </group>
            );
          })}
        </group>
      ))}

      {/* Elevators */}
      {building.elevators.map((elev) => (
        <group key={elev.id}>
          {building.floors.map((fl) => {
            if (!elev.servedFloors.includes(fl.id) || !visibleFloorSet.has(fl.id)) {
              return null;
            }
            return (
              <mesh
                key={`${elev.id}-${fl.id}`}
                position={[elev.position.x, fl.elevationM + fl.heightM / 2, elev.position.y]}
                material={mats.elevatorMat}
                onPointerOver={(e) => {
                  e.stopPropagation();
                  setHoveredObject({
                    label: elev.label,
                    category: elev.firefighterServiceCapable ? 'Fire Service Lift' : 'Cargo Lift',
                    detail: `Serves ${elev.servedFloors.length} levels`
                  });
                }}
                onPointerOut={(e) => {
                  e.stopPropagation();
                  setHoveredObject(null);
                }}
              >
                <boxGeometry args={[elev.cabWidthM, fl.heightM, elev.cabWidthM]} />
              </mesh>
            );
          })}
        </group>
      ))}

      {/* Emergency Exits + Illuminated Exit Headers */}
      {building.exits.map((ex) => {
        if (!visibleFloorSet.has(ex.floorId)) {
          return null;
        }
        const mat = ex.blocked ? mats.exitBlockedMat : mats.exitSafeMat;
        return (
          <group
            key={ex.id}
            position={[ex.position.x, ex.position.y, ex.position.z]}
            onPointerOver={(e) => {
              e.stopPropagation();
              setHoveredObject({
                label: `Emergency Exit: ${ex.label}`,
                category: ex.blocked ? 'BLOCKED EXIT' : 'CLEAR EGRESS',
                detail: `Width ${ex.widthM}m`
              });
            }}
            onPointerOut={(e) => {
              e.stopPropagation();
              setHoveredObject(null);
            }}
          >
            <mesh position={[0, 1.2, 0]} material={mat}>
              <boxGeometry args={[ex.widthM, 2.4, 0.35]} />
            </mesh>
            <mesh position={[0, 2.65, 0]} material={mat}>
              <boxGeometry args={[Math.min(1.6, ex.widthM), 0.28, 0.16]} />
            </mesh>
          </group>
        );
      })}
    </group>
  );
});
