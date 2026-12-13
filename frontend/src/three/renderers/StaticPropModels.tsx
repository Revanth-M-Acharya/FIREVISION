import { Component, Suspense, useMemo, useRef, type ReactNode } from 'react';
import { useGLTF } from '@react-three/drei';
import { useFrame, type ThreeEvent } from '@react-three/fiber';
import * as THREE from 'three';
import { useUiStore } from '../../state/useUiStore';
import type { BuildingModel, HoverObjectMetadata } from '../../types/snapshot';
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
  readonly meta?: HoverObjectMetadata;
}

/**
 * Renders a CC0 GLB model anchored via exact THREE.Box3 minimum Y calculation
 * so its lowest vertex touches the exact target terrain/floor elevation `position[1]`.
 */
function GlbInstance({
  spec,
  position,
  rotationY = 0,
  scaleMultiplier = 1,
  meta
}: SingleStaticAssetProps) {
  const gltf = useGLTF(spec.url);
  const scale = spec.defaultScale * scaleMultiplier;
  const setHoveredObject = useUiStore((s) => s.setHoveredObject);

  const { clonedScene, groundedOffsetY } = useMemo(() => {
    const clone = gltf.scene.clone(true);
    clone.updateMatrixWorld(true);
    clone.traverse((obj) => {
      if ((obj as THREE.Mesh).isMesh) {
        const mesh = obj as THREE.Mesh;
        mesh.castShadow = true;
        mesh.receiveShadow = true;
      }
    });
    const box = new THREE.Box3().setFromObject(clone);
    const localMinY = Number.isFinite(box.min.y) ? box.min.y : -spec.groundOffsetY;
    return {
      clonedScene: clone,
      groundedOffsetY: -localMinY * scale
    };
  }, [gltf.scene, scale, spec.groundOffsetY]);

  const hoverLabel = meta ?? {
    label: spec.label,
    category: 'Facility Asset',
    detail: 'CC0 Industrial / Emergency Asset'
  };

  const handleOver = (e: ThreeEvent<PointerEvent>) => {
    e.stopPropagation();
    setHoveredObject(hoverLabel);
  };
  const handleOut = (e: ThreeEvent<PointerEvent>) => {
    e.stopPropagation();
    setHoveredObject(null);
  };

  return (
    <primitive
      object={clonedScene}
      position={[position[0], position[1] + groundedOffsetY, position[2]]}
      rotation={[0, rotationY, 0]}
      scale={[scale, scale, scale]}
      onPointerOver={handleOver}
      onPointerOut={handleOut}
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
  meta: HoverObjectMetadata;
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
  const fp = groundFloor?.footprint ?? { x: 0, y: 0, widthM: 96, heightM: 56 };
  const terrainY = -0.16;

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

      if (t.includes('datacenter') || t.includes('server')) {
        list.push(
          {
            key: `rack-a-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.storage_locker,
            pos: [cx - 3.0, floor.elevationM, cz - 2.0],
            rot: 0,
            meta: {
              label: 'Server Rack Cluster A',
              category: 'IT Infrastructure',
              detail: room.label
            }
          },
          {
            key: `rack-b-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.storage_locker,
            pos: [cx + 3.0, floor.elevationM, cz - 2.0],
            rot: 0,
            meta: {
              label: 'Server Rack Cluster B',
              category: 'IT Infrastructure',
              detail: room.label
            }
          },
          {
            key: `console-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.command_console,
            pos: [cx, floor.elevationM, cz + 2.4],
            rot: Math.PI,
            meta: { label: 'Control Console', category: 'Data Operations', detail: room.label }
          }
        );
      } else if (t.includes('battery') || t.includes('assembly')) {
        list.push(
          {
            key: `cell-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.generator,
            pos: [cx - 3.2, floor.elevationM, cz],
            rot: 0,
            meta: {
              label: l.includes('robot') ? 'Industrial Robot Cell' : 'Battery Assembly Cell',
              category: 'Manufacturing',
              detail: room.label
            }
          },
          {
            key: `panel-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.relay_panel,
            pos: [cx + 3.4, floor.elevationM, cz - 1.5],
            rot: Math.PI * 0.5,
            meta: { label: 'Electrical Switchgear', category: 'Power Control', detail: room.label }
          },
          {
            key: `drums-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.barrels_rail,
            pos: [cx + 2.8, floor.elevationM, cz + 2.2],
            rot: 0,
            meta: { label: 'Electrolyte & Coolant Bank', category: 'Storage', detail: room.label }
          }
        );
      } else if (t.includes('chemical') || l.includes('chemical')) {
        list.push(
          {
            key: `chem-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.barrels_rail,
            pos: [cx - 2.5, floor.elevationM, cz],
            rot: 0,
            meta: {
              label: 'Chemical Storage Containment',
              category: 'Hazardous Material',
              detail: room.label
            }
          },
          {
            key: `cart-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.medical_cart,
            pos: [cx + 2.5, floor.elevationM, cz + 1.0],
            rot: 0,
            meta: { label: 'Lab Titration Cart', category: 'Chemical Lab', detail: room.label }
          }
        );
      } else if (t.includes('utility') || t.includes('mech') || l.includes('pump')) {
        list.push(
          {
            key: `gen-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.generator,
            pos: [cx - 2.8, floor.elevationM, cz - 1.2],
            rot: 0,
            meta: {
              label: l.includes('pump') ? 'Fire Pump Unit' : 'Backup Generator',
              category: 'Critical Utility',
              detail: room.label
            }
          },
          {
            key: `relay-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.relay_panel,
            pos: [cx + 2.4, floor.elevationM, cz + 1.6],
            rot: Math.PI * 0.5,
            meta: {
              label: 'Electrical Switchgear',
              category: 'Power Distribution',
              detail: room.label
            }
          },
          {
            key: `pipe-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.standpipe,
            pos: [cx + 0.2, floor.elevationM, cz - 2.2],
            rot: 0,
            meta: { label: 'High-Pressure Fire Riser', category: 'Suppression', detail: room.label }
          }
        );
      } else if (
        t.includes('security') ||
        t.includes('lobby') ||
        t.includes('office') ||
        t.includes('inspection')
      ) {
        list.push(
          {
            key: `desk-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.office_desk,
            pos: [cx, floor.elevationM, cz],
            rot: 0,
            meta: { label: 'Control Console Desk', category: 'Command & Admin', detail: room.label }
          },
          {
            key: `comp-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.command_console,
            pos: [cx, floor.elevationM + 0.78, cz],
            rot: 0,
            scale: 0.9,
            meta: {
              label: 'Operations Telemetry Terminal',
              category: 'Command',
              detail: room.label
            }
          },
          {
            key: `chair-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.office_chair,
            pos: [cx, floor.elevationM, cz - 1.3],
            rot: 0,
            meta: { label: 'Operator Workstation', category: 'Command', detail: room.label }
          },
          {
            key: `plant-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.potted_plant,
            pos: [cx + 3.4, floor.elevationM, cz - 1.8],
            rot: 0,
            meta: { label: 'Facility Interior Planter', category: 'Interior', detail: room.label }
          }
        );
      } else if (t.includes('careroom') || l.includes('medical')) {
        list.push(
          {
            key: `bed-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.medical_bed,
            pos: [cx - 2.0, floor.elevationM, cz],
            rot: Math.PI * 0.5,
            meta: { label: 'Trauma Triage Bed', category: 'Medical Room', detail: room.label }
          },
          {
            key: `medkit-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.medical_cart,
            pos: [cx + 2.0, floor.elevationM, cz + 0.8],
            rot: 0,
            meta: {
              label: 'Medical Kit & Trauma Cart',
              category: 'Medical Room',
              detail: room.label
            }
          }
        );
      } else if (t.includes('warehouse') || t.includes('logistics')) {
        list.push({
          key: `cargo-${room.id}`,
          spec: STATIC_MODEL_MANIFEST.storage_locker,
          pos: [cx, floor.elevationM, cz],
          rot: Math.PI * 0.5,
          meta: {
            label: 'Automated Storage Rack',
            category: 'Warehouse / Dock',
            detail: room.label
          }
        });
      }
    }

    for (const stair of building.staircases) {
      for (const fl of building.floors) {
        if (!stair.connectedFloors.includes(fl.id) || !visibleFloorIds.has(fl.id)) continue;
        list.push({
          key: `scba-${stair.id}-${fl.id}`,
          spec: STATIC_MODEL_MANIFEST.relay_panel,
          pos: [stair.position.x - 2.2, fl.elevationM, stair.position.y],
          rot: 0,
          scale: 0.85,
          meta: {
            label: 'SCBA & Fire Cabinet Station',
            category: 'Life Safety',
            detail: `${stair.label} • ${fl.label}`
          }
        });
      }
    }

    return list.slice(0, 56);
  }, [building.floors, building.rooms, building.staircases, visibleFloorIds]);

  return (
    <GlbErrorBoundary>
      <Suspense fallback={null}>
        <group name="static-glb-equipment">
          {/* Ground Exterior Emergency Bays, Parking Vehicles & Campus Assets — All auto-grounded */}
          {groundVisible && (
            <>
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.firetruck}
                position={[fp.x + 16, terrainY, fp.y + fp.heightM + 6.5]}
                rotationY={Math.PI * 0.5}
                scaleMultiplier={1.25}
                meta={{
                  label: 'Engine 1 Fire Apparatus',
                  category: 'Emergency Fleet',
                  detail: 'South Staging Apron'
                }}
              />
              <mesh position={[fp.x + 17.5, terrainY + 3.45, fp.y + fp.heightM + 6.5]}>
                <boxGeometry args={[0.45, 0.26, 1.35]} />
                <meshStandardMaterial
                  ref={fireBeaconRedRef}
                  color="#ef4444"
                  emissive="#ef4444"
                  emissiveIntensity={2.0}
                  toneMapped={false}
                />
              </mesh>
              <mesh position={[fp.x + 19.8, terrainY + 0.9, fp.y + fp.heightM + 6.5]}>
                <boxGeometry args={[0.12, 0.3, 1.9]} />
                <meshStandardMaterial
                  color="#fef9c3"
                  emissive="#fde047"
                  emissiveIntensity={1.5}
                  toneMapped={false}
                />
              </mesh>

              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.ambulance}
                position={[fp.x + fp.widthM - 16, terrainY, fp.y + fp.heightM + 6.5]}
                rotationY={-Math.PI * 0.5}
                scaleMultiplier={1.25}
                meta={{
                  label: 'EMS Rescue Unit 4',
                  category: 'Emergency Fleet',
                  detail: 'Medical Triage Bay'
                }}
              />
              <mesh position={[fp.x + fp.widthM - 17.4, terrainY + 3.45, fp.y + fp.heightM + 6.5]}>
                <boxGeometry args={[0.4, 0.24, 1.25]} />
                <meshStandardMaterial
                  ref={emsBeaconRef}
                  color="#f59e0b"
                  emissive="#f59e0b"
                  emissiveIntensity={1.8}
                  toneMapped={false}
                />
              </mesh>

              {/* West Employee & Hazmat Parking Vehicles */}
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.van}
                position={[fp.x - 10, terrainY, fp.y + 10]}
                rotationY={Math.PI * 0.5}
                scaleMultiplier={1.2}
                meta={{
                  label: 'Hazmat Support Van',
                  category: 'Facility Fleet',
                  detail: 'West Parking Stall'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.sedan}
                position={[fp.x - 10, terrainY, fp.y + 18]}
                rotationY={Math.PI * 0.5}
                scaleMultiplier={1.2}
                meta={{
                  label: 'Safety Officer Vehicle',
                  category: 'Facility Fleet',
                  detail: 'West Parking Stall'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.sedan}
                position={[fp.x - 10, terrainY, fp.y + 26]}
                rotationY={Math.PI * 0.5}
                scaleMultiplier={1.2}
                meta={{
                  label: 'Inspector Sedan',
                  category: 'Facility Fleet',
                  detail: 'West Parking Stall'
                }}
              />

              {/* Security Gatehouse Portal & Guardrails */}
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.security_gate}
                position={[fp.x - 11.5, terrainY, fp.y + fp.heightM + 4.2]}
                rotationY={Math.PI * 0.5}
                meta={{
                  label: 'AMC-01 Main Security Portal',
                  category: 'Campus Access',
                  detail: 'Badge & Barrier Gate'
                }}
              />

              {/* East Freight Loading Dock & Service Waste Containment */}
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.dumpster_container}
                position={[fp.x + fp.widthM + 6.5, terrainY, fp.y + 38]}
                rotationY={0}
                meta={{
                  label: 'Waste & Scrap Container',
                  category: 'Service Yard',
                  detail: 'East Logistics Zone'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.waste_bin}
                position={[fp.x + fp.widthM + 3.5, terrainY, fp.y + 44]}
                meta={{
                  label: 'Sorting Refuse Bin',
                  category: 'Service Yard',
                  detail: 'East Logistics Zone'
                }}
              />

              {/* Medical Triage Stretcher & Planters */}
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.medical_bed}
                position={[fp.x + fp.widthM - 7, terrainY, fp.y + fp.heightM + 5.2]}
                rotationY={Math.PI * 0.5}
                meta={{
                  label: 'Mobile Trauma Stretcher',
                  category: 'EMS Triage',
                  detail: 'Exterior Bay'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.potted_plant}
                position={[fp.x + 15, terrainY, fp.y - 2.2]}
                meta={{
                  label: 'Visitor Plaza Planter',
                  category: 'Campus',
                  detail: 'North Entrance'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.potted_plant}
                position={[fp.x + 21, terrainY, fp.y - 2.2]}
                meta={{
                  label: 'Visitor Plaza Planter',
                  category: 'Campus',
                  detail: 'North Entrance'
                }}
              />

              {/* Cones & Fence Rails */}
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.safety_cone}
                position={[fp.x + 24, terrainY, fp.y + fp.heightM + 3.8]}
                meta={{
                  label: 'Exclusion Zone Cone',
                  category: 'Perimeter Safety',
                  detail: 'Fire Lane Border'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.safety_cone}
                position={[fp.x + 8, terrainY, fp.y + fp.heightM + 3.8]}
                meta={{
                  label: 'Exclusion Zone Cone',
                  category: 'Perimeter Safety',
                  detail: 'Fire Lane Border'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.fence_rail}
                position={[fp.x + 32, terrainY, fp.y + fp.heightM + 3.6]}
                rotationY={0}
                meta={{
                  label: 'Safety Barrier Rail',
                  category: 'Perimeter Safety',
                  detail: 'Front Walkway'
                }}
              />
            </>
          )}

          {/* Top Mechanical Level Penthouse & Rooftop HVAC / Cooling Towers / Comms */}
          {roofVisible && topFloor && (
            <>
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.generator}
                position={[fp.x + fp.widthM - 16, topFloor.elevationM, fp.y + 10]}
                rotationY={Math.PI * 0.5}
                meta={{
                  label: 'Main Diesel Generator 2MW',
                  category: 'Utility Plant',
                  detail: 'Level M Penthouse'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.hvac_chiller}
                position={[fp.x + fp.widthM - 28, topFloor.elevationM, fp.y + 11]}
                rotationY={0}
                meta={{
                  label: 'Industrial HVAC Chiller',
                  category: 'Ventilation',
                  detail: 'Level M Penthouse'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.cooling_tower}
                position={[fp.x + fp.widthM - 38, topFloor.elevationM, fp.y + 10]}
                rotationY={0}
                meta={{
                  label: 'Cooling Tower Exhaust Stack',
                  category: 'HVAC Plant',
                  detail: 'Level M Penthouse'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.air_duct_elbow}
                position={[fp.x + fp.widthM - 33, topFloor.elevationM, fp.y + 13]}
                rotationY={Math.PI * 0.5}
                meta={{
                  label: 'HVAC Air Duct Trunk',
                  category: 'Ventilation',
                  detail: 'Level M Penthouse'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.satellite_dish}
                position={[fp.x + 12, topFloor.elevationM, fp.y + 10]}
                rotationY={Math.PI * 0.35}
                meta={{
                  label: 'Emergency Comms Uplink',
                  category: 'Communications',
                  detail: 'Level M Penthouse'
                }}
              />
              <mesh position={[fp.x + fp.widthM - 16, topFloor.elevationM + 1.5, fp.y + 10]}>
                <sphereGeometry args={[0.18, 10, 10]} />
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

          {/* Interior Factory & Lab Props */}
          {interiorProps.map((item) => (
            <GlbInstance
              key={item.key}
              spec={item.spec}
              position={item.pos}
              rotationY={item.rot}
              scaleMultiplier={item.scale}
              meta={item.meta}
            />
          ))}
          <mesh position={[fp.x + 32, (groundFloor?.elevationM ?? 0) + 1.4, fp.y + 12]}>
            <boxGeometry args={[0.3, 0.1, 0.1]} />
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
