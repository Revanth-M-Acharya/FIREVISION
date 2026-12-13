import { Component, Suspense, useEffect, useMemo, type ReactNode } from 'react';
import { useGLTF } from '@react-three/drei';
import * as THREE from 'three';
import type { BuildingModel } from '../../types/snapshot';
import { STATIC_MODEL_MANIFEST, type StaticModelAssetSpec } from '../assets/staticModelManifest';

class GlbErrorBoundary extends Component<
  { readonly children: ReactNode },
  { readonly hasError: boolean }
> {
  state = { hasError: false };

  static getDerivedStateFromError() {
    return { hasError: true };
  }

  render() {
    if (this.state.hasError) {
      return null;
    }
    return this.props.children;
  }
}

interface SingleStaticAssetProps {
  readonly spec: StaticModelAssetSpec;
  readonly position: readonly [number, number, number];
  readonly rotationY?: number;
  readonly scaleMultiplier?: number;
}

function GlbInstance({
  spec,
  position,
  rotationY = 0,
  scaleMultiplier = 1
}: SingleStaticAssetProps) {
  const gltf = useGLTF(spec.url);
  const scale = spec.defaultScale * scaleMultiplier;

  const clonedScene = useMemo(() => {
    const clone = gltf.scene.clone(true);
    clone.traverse((obj) => {
      if ((obj as THREE.Mesh).isMesh) {
        const mesh = obj as THREE.Mesh;
        mesh.castShadow = true;
        mesh.receiveShadow = true;
      }
    });
    return clone;
  }, [gltf.scene]);

  useEffect(() => {
    return () => {
      clonedScene.traverse((obj) => {
        if ((obj as THREE.Mesh).isMesh) {
          const mesh = obj as THREE.Mesh;
          mesh.geometry = new THREE.BufferGeometry();
        }
      });
    };
  }, [clonedScene]);

  return (
    <primitive
      object={clonedScene}
      position={[position[0], position[1] + spec.groundOffsetY * scale, position[2]]}
      rotation={[0, rotationY, 0]}
      scale={[scale, scale, scale]}
    />
  );
}

interface StaticPropModelsProps {
  readonly building: BuildingModel;
  readonly selectedFloorId: number;
  readonly floorIsolationOnly: boolean;
}

interface PlacementItem {
  key: string;
  spec: StaticModelAssetSpec;
  pos: [number, number, number];
  rot: number;
  scale?: number;
}

export function StaticPropModels({
  building,
  selectedFloorId,
  floorIsolationOnly
}: StaticPropModelsProps) {
  const groundFloor = building.floors[0];
  const topFloor = building.floors[building.floors.length - 1];
  const fp = groundFloor?.footprint ?? { x: 0, y: 0, widthM: 48, heightM: 32 };

  const visibleFloorIds = useMemo(() => {
    if (floorIsolationOnly) {
      return new Set([selectedFloorId]);
    }
    return new Set(building.floors.map((f) => f.id));
  }, [building.floors, floorIsolationOnly, selectedFloorId]);

  const groundVisible = groundFloor ? visibleFloorIds.has(groundFloor.id) : true;
  const roofVisible = topFloor ? visibleFloorIds.has(topFloor.id) : true;

  const interiorProps = useMemo(() => {
    const list: PlacementItem[] = [];
    for (const room of building.rooms) {
      if (!visibleFloorIds.has(room.floorId) || room.boundary.length === 0) continue;
      const floor = building.floors.find((f) => f.id === room.floorId);
      if (!floor) continue;
      const cx = room.boundary.reduce((s, p) => s + p.x, 0) / room.boundary.length;
      const cz = room.boundary.reduce((s, p) => s + p.y, 0) / room.boundary.length;
      const t = room.type.toLowerCase();
      const l = room.label.toLowerCase();

      if (t.includes('server') || t.includes('data')) {
        list.push(
          {
            key: `rack-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.storage_locker,
            pos: [cx - 1.4, floor.elevationM, cz - 1.2],
            rot: 0
          },
          {
            key: `console-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.command_console,
            pos: [cx + 1.4, floor.elevationM, cz + 0.8],
            rot: Math.PI
          }
        );
      } else if (t.includes('utility') || t.includes('mech') || l.includes('utility')) {
        list.push(
          {
            key: `relay-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.relay_panel,
            pos: [cx - 1.4, floor.elevationM, cz + 1.0],
            rot: Math.PI * 0.5
          },
          {
            key: `pipe-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.standpipe,
            pos: [cx + 1.5, floor.elevationM, cz - 1.0],
            rot: 0
          },
          {
            key: `drums-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.barrels_rail,
            pos: [cx + 0.2, floor.elevationM, cz + 1.5],
            rot: 0
          }
        );
      } else if (l.includes('lobby') || t.includes('reception') || t.includes('security')) {
        list.push(
          {
            key: `desk-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.office_desk,
            pos: [cx, floor.elevationM, cz],
            rot: 0
          },
          {
            key: `comp-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.office_computer,
            pos: [cx, floor.elevationM + 0.76, cz],
            rot: 0,
            scale: 0.9
          },
          {
            key: `chair-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.office_chair,
            pos: [cx, floor.elevationM, cz - 1.0],
            rot: 0
          }
        );
      } else if (l.includes('med') || t.includes('clinic') || l.includes('ward')) {
        list.push({
          key: `bed-${room.id}`,
          spec: STATIC_MODEL_MANIFEST.medical_bed,
          pos: [cx, floor.elevationM, cz],
          rot: Math.PI * 0.5
        });
      }
    }

    for (const door of building.doors.slice(0, 6)) {
      if (!visibleFloorIds.has(door.floorId)) continue;
      list.push({
        key: `df-${door.id}`,
        spec: STATIC_MODEL_MANIFEST.door_frame,
        pos: [door.position.x, door.position.y, door.position.z],
        rot: door.rotationY
      });
    }

    for (const stair of building.staircases) {
      for (const fl of building.floors) {
        if (!stair.connectedFloors.includes(fl.id) || !visibleFloorIds.has(fl.id)) continue;
        list.push({
          key: `elamp-${stair.id}-${fl.id}`,
          spec: STATIC_MODEL_MANIFEST.emergency_lamp,
          pos: [stair.position.x, fl.elevationM + fl.heightM * 0.8, stair.position.y],
          rot: 0
        });
      }
    }

    return list.slice(0, 28);
  }, [building.doors, building.floors, building.rooms, building.staircases, visibleFloorIds]);

  return (
    <GlbErrorBoundary>
      <Suspense fallback={null}>
        <group name="static-glb-equipment">
          {/* Ground Exterior Fire/EMS Bays & Triage Props */}
          {groundVisible && (
            <>
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.firetruck}
                position={[fp.x + 8, -0.14, fp.y + fp.heightM + 5.2]}
                rotationY={Math.PI * 0.5}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.ambulance}
                position={[fp.x + fp.widthM - 9, -0.14, fp.y + fp.heightM + 5.2]}
                rotationY={-Math.PI * 0.5}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.medical_bed}
                position={[fp.x + fp.widthM - 4.2, -0.14, fp.y + fp.heightM + 4.4]}
                rotationY={Math.PI * 0.5}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.safety_cone}
                position={[fp.x + 13.2, -0.14, fp.y + fp.heightM + 3.2]}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.safety_cone}
                position={[fp.x + 3.0, -0.14, fp.y + fp.heightM + 3.2]}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.safety_cone}
                position={[fp.x + fp.widthM - 13.4, -0.14, fp.y + fp.heightM + 3.2]}
              />
            </>
          )}

          {/* Top Floor / Mechanical Plant Chiller + Generator */}
          {roofVisible && topFloor && (
            <>
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.generator}
                position={[fp.x + fp.widthM - 5.5, topFloor.elevationM, fp.y + 4.5]}
                rotationY={Math.PI * 0.5}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.hvac_chiller}
                position={[fp.x + fp.widthM - 11, topFloor.elevationM, fp.y + 4.8]}
                rotationY={0}
              />
            </>
          )}

          {/* Interior Facility Props (Desks, Computers, Racks, Relays, Standpipes, Lamps) */}
          {interiorProps.map((item) => (
            <GlbInstance
              key={item.key}
              spec={item.spec}
              position={item.pos}
              rotationY={item.rot}
              scaleMultiplier={item.scale}
            />
          ))}
        </group>
      </Suspense>
    </GlbErrorBoundary>
  );
}
