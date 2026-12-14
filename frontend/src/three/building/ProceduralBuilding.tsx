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

  const visibleFloors = building.floors;

  const topFloor = building.floors[building.floors.length - 1];
  const groundFp = building.floors[0]?.footprint ?? { x: 0, y: 0, widthM: 140, heightM: 84 };

  const visibleFloorSet = useMemo(
    () =>
      floorIsolationOnly ? new Set([selectedFloorId]) : new Set(building.floors.map((f) => f.id)),
    [building.floors, floorIsolationOnly, selectedFloorId]
  );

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
      {/* Floor Plates (Active floor 100% vs non-selected floors 20% glass translucency in isolation mode) */}
      {visibleFloors.map((floor) => {
        const selected = floor.id === selectedFloorId;
        const ghosted = floorIsolationOnly && !selected;
        const cx = floor.footprint.x + floor.footprint.widthM / 2;
        const cz = floor.footprint.y + floor.footprint.heightM / 2;
        return (
          <group key={floor.id} position={[cx, floor.elevationM - 0.12, cz]}>
            <mesh
              material={
                ghosted ? mats.floorGhostMat : selected ? mats.floorSelected : mats.floorDefault
              }
              receiveShadow={!ghosted}
              onClick={(e) => {
                e.stopPropagation();
                onSelectFloor(floor.id);
              }}
            >
              <boxGeometry args={[floor.footprint.widthM, 0.22, floor.footprint.heightM]} />
            </mesh>
            {!ghosted && (
              <>
                {/* Perimeter structural steel fascia trim */}
                <mesh position={[0, 0.02, 0]} material={mats.columnMat}>
                  <boxGeometry
                    args={[floor.footprint.widthM + 0.14, 0.08, floor.footprint.heightM + 0.14]}
                  />
                </mesh>
                {/* Structural Concrete Columns + Overhead Steel Portal Beams */}
                {[-0.44, -0.22, 0, 0.22, 0.44].map((xFrac) => (
                  <group key={`bay-${floor.id}-${xFrac}`}>
                    {[-floor.footprint.heightM * 0.45, 0, floor.footprint.heightM * 0.45].map(
                      (colZ) => (
                        <mesh
                          key={`col-${floor.id}-${xFrac}-${colZ}`}
                          position={[
                            floor.footprint.widthM * xFrac,
                            floor.heightM / 2 + 0.11,
                            colZ
                          ]}
                          material={mats.columnMat}
                          castShadow
                          receiveShadow
                        >
                          <boxGeometry args={[0.48, floor.heightM, 0.48]} />
                        </mesh>
                      )
                    )}
                    <mesh
                      position={[floor.footprint.widthM * xFrac, floor.heightM - 0.18, 0]}
                      material={mats.portalBeamMat}
                    >
                      <boxGeometry args={[0.36, 0.45, floor.footprint.heightM * 0.92]} />
                    </mesh>
                  </group>
                ))}
              </>
            )}
          </group>
        );
      })}

      {/* Exterior Observation Balconies (Level 1 & Level 2 South Facade) */}
      {visibleFloors
        .filter((f) => visibleFloorSet.has(f.id) && (f.id === 2 || f.id === 3))
        .map((floor) => (
          <group
            key={`balcony-${floor.id}`}
            position={[
              floor.footprint.x + floor.footprint.widthM * 0.5,
              floor.elevationM,
              floor.footprint.y + floor.footprint.heightM + 1.4
            ]}
          >
            <mesh material={mats.catwalkMat} receiveShadow castShadow>
              <boxGeometry args={[28, 0.18, 2.8]} />
            </mesh>
            <mesh position={[0, 0.65, 1.32]} material={mats.glassPartitionMat}>
              <boxGeometry args={[28, 1.15, 0.08]} />
            </mesh>
            <mesh position={[0, 1.25, 1.32]} material={mats.steelRailingMat}>
              <boxGeometry args={[28, 0.08, 0.1]} />
            </mesh>
          </group>
        ))}

      {/* Vertical Service Roof Access Ladder with Safety Cage (Ground -> Level M) */}
      {!floorIsolationOnly && topFloor && (
        <group
          position={[groundFp.x + groundFp.widthM - 2, 0, groundFp.y + groundFp.heightM - 6]}
          onPointerOver={(e) => {
            e.stopPropagation();
            setHoveredObject({
              label: 'East Mechanical Service Ladder',
              category: 'Vertical Access',
              detail: 'Caged maintenance ladder connecting Ground to Level M roof',
              status: 'Locked • Authorized Access'
            });
          }}
          onPointerOut={(e) => {
            e.stopPropagation();
            setHoveredObject(null);
          }}
        >
          <mesh
            position={[0.35, (topFloor.elevationM + 1.2) / 2, -0.3]}
            material={mats.safetyYellowMat}
          >
            <boxGeometry args={[0.08, topFloor.elevationM + 1.2, 0.08]} />
          </mesh>
          <mesh
            position={[0.35, (topFloor.elevationM + 1.2) / 2, 0.3]}
            material={mats.safetyYellowMat}
          >
            <boxGeometry args={[0.08, topFloor.elevationM + 1.2, 0.08]} />
          </mesh>
          <mesh position={[0.7, topFloor.elevationM / 2 + 2.5, 0]} material={mats.steelRailingMat}>
            <cylinderGeometry args={[0.45, 0.45, topFloor.elevationM - 2, 10, 1, true]} />
          </mesh>
        </group>
      )}

      {/* Rooms (Active floor 100% + highlighted room vs translucent perimeter on non-selected floors) */}
      {roomGeometries.map(({ room, floorGeo, wallGeo, edgeGeo }) => {
        const isGhostedFloor = floorIsolationOnly && room.floorId !== selectedFloorId;
        const yBase = floorElevationMap.get(room.floorId) ?? 0;
        const isSelected = room.id === selectedRoomId;
        const roomType = room.type.toLowerCase();
        const isIndustrialHall =
          roomType.includes('assembly') ||
          roomType.includes('battery') ||
          roomType.includes('warehouse') ||
          roomType.includes('chemical');
        const floorMat = isSelected
          ? mats.roomHighlighted
          : isIndustrialHall
            ? mats.epoxyHallMat
            : mats.corridorMat;
        if (isGhostedFloor) {
          return (
            <group key={room.id} position={[0, yBase, 0]}>
              <mesh geometry={wallGeo} material={mats.wallGhostMat} />
            </group>
          );
        }
        return (
          <group key={room.id} position={[0, yBase, 0]}>
            <mesh
              geometry={floorGeo}
              material={floorMat}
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
                  detail: `Floor #${room.floorId} • Ceiling ${room.ceilingHeightM}m • Fire Zone #${room.zoneId}`,
                  status: room.id === 201 ? 'Active Thermal Hazard' : 'Operational'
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

      {/* Corridors / Hallways + Glazed Sightline Partitions */}
      {building.corridors.map((corr) => {
        if (!visibleFloorSet.has(corr.floorId)) {
          return null;
        }
        const len = Math.hypot(corr.end.x - corr.start.x, corr.end.z - corr.start.z);
        const mx = (corr.start.x + corr.end.x) / 2;
        const mz = (corr.start.z + corr.end.z) / 2;
        const isHorizontal =
          Math.abs(corr.end.x - corr.start.x) >= Math.abs(corr.end.z - corr.start.z);
        const angle =
          Math.atan2(corr.end.x - corr.start.x, corr.end.z - corr.start.z) - Math.PI / 2;
        return (
          <group
            key={corr.id}
            position={[mx, corr.start.y + 0.04, mz]}
            rotation={[0, isHorizontal ? 0 : angle, 0]}
          >
            <mesh material={mats.corridorMat}>
              <boxGeometry args={[Math.max(1, len), 0.08, corr.widthM]} />
            </mesh>
            {isHorizontal && len > 40 && (
              <mesh position={[0, 0.6, -corr.widthM / 2]} material={mats.glassPartitionMat}>
                <boxGeometry args={[len * 0.4, 1.1, 0.06]} />
              </mesh>
            )}
          </group>
        );
      })}

      {/* Doors & Industrial Gates */}
      {building.doors.map((door) => {
        if (!visibleFloorSet.has(door.floorId)) {
          return null;
        }
        const isIndustrialGate = door.widthM >= 3.0;
        return (
          <mesh
            key={door.id}
            position={[door.position.x, door.position.y + door.heightM / 2, door.position.z]}
            rotation={[0, door.rotationY + (door.open ? 0.85 : 0), 0]}
            material={
              isIndustrialGate
                ? mats.portalBeamMat
                : door.open
                  ? mats.doorOpenMat
                  : mats.doorFireMat
            }
            onPointerOver={(e) => {
              e.stopPropagation();
              setHoveredObject({
                label: isIndustrialGate
                  ? `Industrial Roll-Up Gate #${door.id}`
                  : door.fireRated
                    ? `Fire-Rated Door #${door.id}`
                    : `Door #${door.id}`,
                category: isIndustrialGate ? 'Freight & Logistics Gate' : 'Egress & Access Portal',
                detail: `Width ${door.widthM}m × ${door.heightM}m • Floor #${door.floorId}`,
                status: door.open ? 'Open' : 'Closed / Fire-Sealed'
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
                    category: stair.enclosed
                      ? 'Vertical Access • Stairwell'
                      : 'Exterior Fire Escape',
                    detail: `Serves ${stair.connectedFloors.length} levels (Width ${stair.widthM}m)`,
                    status: stair.enclosed ? 'Pressurized & Clear' : 'Exterior Clear'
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
                    category: elev.firefighterServiceCapable
                      ? 'Vertical Transport • Fire Lift'
                      : 'Vertical Transport • Cargo Lift',
                    detail: `Serves ${elev.servedFloors.length} levels • Phase I Recall`,
                    status: elev.firefighterServiceCapable ? 'Fire Service Ready' : 'Locked Out'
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
                category: 'Life Safety Egress',
                detail: `Muster egress door • Width ${ex.widthM}m`,
                status: ex.blocked ? 'BLOCKED BY SMOKE' : 'CLEAR EGRESS'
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
