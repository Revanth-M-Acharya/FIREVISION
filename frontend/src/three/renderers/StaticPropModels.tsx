import { Component, Suspense, useEffect, useMemo, useRef, type ReactNode } from 'react';
import { useGLTF } from '@react-three/drei';
import { useFrame } from '@react-three/fiber';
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
  readonly animated?: boolean;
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
  floorIsolationOnly,
  animated = true
}: StaticPropModelsProps) {
  const fireBeaconRedRef = useRef<THREE.MeshStandardMaterial>(null);
  const fireBeaconAmberRef = useRef<THREE.MeshStandardMaterial>(null);
  const emsBeaconRef = useRef<THREE.MeshStandardMaterial>(null);
  const ledStripRef = useRef<THREE.MeshStandardMaterial>(null);

  useFrame(({ clock }) => {
    if (!animated) return;
    const t = clock.elapsedTime;
    const pulseA = Math.sin(t * 7.5) > 0 ? 2.4 : 0.2;
    const pulseB = Math.sin(t * 7.5) <= 0 ? 2.2 : 0.2;
    if (fireBeaconRedRef.current) fireBeaconRedRef.current.emissiveIntensity = pulseA;
    if (fireBeaconAmberRef.current) fireBeaconAmberRef.current.emissiveIntensity = pulseB;
    if (emsBeaconRef.current) emsBeaconRef.current.emissiveIntensity = pulseB;
    if (ledStripRef.current) {
      ledStripRef.current.emissiveIntensity = 0.7 + 0.5 * Math.sin(t * 3.2);
    }
  });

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
          },
          {
            key: `laptop-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.laptop,
            pos: [cx + 0.5, floor.elevationM + 0.02, cz + 1.4],
            rot: Math.PI * 0.8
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
          },
          {
            key: `plant-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.potted_plant,
            pos: [cx + 2.2, floor.elevationM, cz - 1.4],
            rot: 0
          }
        );
      } else if (
        l.includes('med') ||
        t.includes('clinic') ||
        l.includes('ward') ||
        t.includes('lab')
      ) {
        list.push(
          {
            key: `bed-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.medical_bed,
            pos: [cx - 0.8, floor.elevationM, cz],
            rot: Math.PI * 0.5
          },
          {
            key: `cart-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.medical_cart,
            pos: [cx + 1.4, floor.elevationM, cz + 0.6],
            rot: 0
          }
        );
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

    return list.slice(0, 34);
  }, [building.doors, building.floors, building.rooms, building.staircases, visibleFloorIds]);

  return (
    <GlbErrorBoundary>
      <Suspense fallback={null}>
        <group name="static-glb-equipment">
          {/* Exterior Campus Vehicles, Service Yard, Parking, Gate & Plants */}
          {groundVisible && (
            <>
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.firetruck}
                position={[fp.x + 8, -0.14, fp.y + fp.heightM + 5.2]}
                rotationY={Math.PI * 0.5}
              />
              {/* Living Blinking Lightbar & Headlights on Fire Engine */}
              <mesh position={[fp.x + 9.2, 2.75, fp.y + fp.heightM + 5.2]}>
                <boxGeometry args={[0.35, 0.22, 1.1]} />
                <meshStandardMaterial
                  ref={fireBeaconRedRef}
                  color="#ef4444"
                  emissive="#ef4444"
                  emissiveIntensity={2.0}
                  toneMapped={false}
                />
              </mesh>
              <mesh position={[fp.x + 10.9, 0.75, fp.y + fp.heightM + 5.2]}>
                <boxGeometry args={[0.1, 0.25, 1.6]} />
                <meshStandardMaterial
                  color="#fef9c3"
                  emissive="#fde047"
                  emissiveIntensity={1.5}
                  toneMapped={false}
                />
              </mesh>

              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.ambulance}
                position={[fp.x + fp.widthM - 9, -0.14, fp.y + fp.heightM + 5.2]}
                rotationY={-Math.PI * 0.5}
              />
              {/* Living EMS Lightbar */}
              <mesh position={[fp.x + fp.widthM - 10.1, 2.75, fp.y + fp.heightM + 5.2]}>
                <boxGeometry args={[0.32, 0.22, 1.0]} />
                <meshStandardMaterial
                  ref={emsBeaconRef}
                  color="#f59e0b"
                  emissive="#f59e0b"
                  emissiveIntensity={1.8}
                  toneMapped={false}
                />
              </mesh>

              {/* Facility Van + Staff Sedans in West Parking Lot */}
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.van}
                position={[fp.x - 8, -0.16, fp.y + 6]}
                rotationY={Math.PI * 0.5}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.sedan}
                position={[fp.x - 8, -0.16, fp.y + 13]}
                rotationY={Math.PI * 0.5}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.sedan}
                position={[fp.x - 8, -0.16, fp.y + 20]}
                rotationY={Math.PI * 0.5}
              />

              {/* Security Access Portal at South Gate */}
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.security_gate}
                position={[fp.x - 8.8, -0.16, fp.y + fp.heightM + 3.2]}
                rotationY={Math.PI * 0.5}
              />

              {/* Service / Waste Yard Dumpster & Refuse Bins */}
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.dumpster_container}
                position={[fp.x + fp.widthM + 4.4, -0.18, fp.y + 18]}
                rotationY={0}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.waste_bin}
                position={[fp.x + fp.widthM + 2.5, -0.18, fp.y + 22]}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.waste_bin}
                position={[fp.x + fp.widthM + 4.0, -0.18, fp.y + 22]}
              />

              {/* Entrance Planters & Medical Triage Bed */}
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.medical_bed}
                position={[fp.x + fp.widthM - 4.2, -0.14, fp.y + fp.heightM + 4.4]}
                rotationY={Math.PI * 0.5}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.potted_plant}
                position={[fp.x + fp.widthM * 0.44, -0.12, fp.y + fp.heightM + 2.1]}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.potted_plant}
                position={[fp.x + fp.widthM * 0.56, -0.12, fp.y + fp.heightM + 2.1]}
              />

              {/* Safety Perimeter Cones & Barrier Rails */}
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.fence_rail}
                position={[fp.x + 17.5, -0.14, fp.y + fp.heightM + 3.0]}
                rotationY={0}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.fence_rail}
                position={[fp.x + fp.widthM - 17.5, -0.14, fp.y + fp.heightM + 3.0]}
                rotationY={0}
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

          {/* Top Floor / Rooftop HVAC Chiller, Generator, Cooling Tower, Ducts & Comms Dish */}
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
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.cooling_tower}
                position={[fp.x + fp.widthM - 15.5, topFloor.elevationM, fp.y + 4.5]}
                rotationY={0}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.air_duct_elbow}
                position={[fp.x + fp.widthM - 13.2, topFloor.elevationM, fp.y + 5.8]}
                rotationY={Math.PI * 0.5}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.satellite_dish}
                position={[fp.x + 6, topFloor.elevationM, fp.y + 5]}
                rotationY={Math.PI * 0.35}
              />
              {/* Blinking Equipment Warning LED on Rooftop Plant */}
              <mesh position={[fp.x + fp.widthM - 5.5, topFloor.elevationM + 1.25, fp.y + 4.5]}>
                <sphereGeometry args={[0.14, 10, 10]} />
                <meshStandardMaterial
                  ref={fireBeaconAmberRef}
                  color="#f59e0b"
                  emissive="#f59e0b"
                  emissiveIntensity={1.6}
                  toneMapped={false}
                />
              </mesh>
            </>
          )}

          {/* Interior Equipment Props & Subtle Blinking Console Telemetry LED */}
          {interiorProps.map((item) => (
            <GlbInstance
              key={item.key}
              spec={item.spec}
              position={item.pos}
              rotationY={item.rot}
              scaleMultiplier={item.scale}
            />
          ))}
          <mesh position={[fp.x + 8, (groundFloor?.elevationM ?? 0) + 1.35, fp.y + 6]}>
            <boxGeometry args={[0.25, 0.08, 0.08]} />
            <meshStandardMaterial
              ref={ledStripRef}
              color="#22c55e"
              emissive="#22c55e"
              emissiveIntensity={1.0}
              toneMapped={false}
            />
          </mesh>
        </group>
      </Suspense>
    </GlbErrorBoundary>
  );
}
