import { Component, Suspense, useMemo, useRef, type ReactNode } from 'react';
import { useGLTF } from '@react-three/drei';
import { useFrame, type ThreeEvent } from '@react-three/fiber';
import * as THREE from 'three';
import { useUiStore } from '../../state/useUiStore';
import type { BuildingModel, HoverObjectMetadata } from '../../types/snapshot';
import { STATIC_MODEL_MANIFEST, type StaticModelAssetSpec } from '../assets/staticModelManifest';
import { computeVehicleChoreography } from './EventCinematics';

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
    detail: 'CC0 Industrial / Emergency Asset',
    status: 'Operational'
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
  readonly tick?: number;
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
  tick = 26,
  selectedFloorId,
  floorIsolationOnly,
  animated = true
}: StaticPropModelsProps) {
  const fireBeaconRedRef = useRef<THREE.MeshStandardMaterial>(null);
  const fireBeaconAmberRef = useRef<THREE.MeshStandardMaterial>(null);
  const emsBeaconRef = useRef<THREE.MeshStandardMaterial>(null);
  const ledStripRef = useRef<THREE.MeshStandardMaterial>(null);
  const fireGroupRef = useRef<THREE.Group>(null);
  const emsGroupRef = useRef<THREE.Group>(null);

  const groundFloor = building.floors[0];
  const topFloor = building.floors[building.floors.length - 1];
  const fp = useMemo(
    () => groundFloor?.footprint ?? { x: 0, y: 0, widthM: 140, heightM: 84 },
    [groundFloor?.footprint]
  );
  const roofFp = topFloor?.footprint ?? { x: 14, y: 10, widthM: 112, heightM: 64 };
  const bayY = -0.155;
  const apronY = -0.14;
  const roadY = -0.18;

  const choreography = useMemo(() => computeVehicleChoreography(tick, fp, -0.155), [tick, fp]);

  useFrame(({ clock }, delta) => {
    const smooth = 1 - Math.exp(-Math.min(delta, 0.1) * 5.2);
    if (fireGroupRef.current) {
      const [tx, ty, tz] = choreography.fireEngine.position;
      fireGroupRef.current.position.x = THREE.MathUtils.lerp(
        fireGroupRef.current.position.x,
        tx,
        smooth
      );
      fireGroupRef.current.position.y = ty;
      fireGroupRef.current.position.z = THREE.MathUtils.lerp(
        fireGroupRef.current.position.z,
        tz,
        smooth
      );
      fireGroupRef.current.rotation.y = THREE.MathUtils.lerp(
        fireGroupRef.current.rotation.y,
        choreography.fireEngine.rotationY,
        smooth
      );
    }
    if (emsGroupRef.current) {
      const [ax, ay, az] = choreography.ambulance.position;
      emsGroupRef.current.position.x = THREE.MathUtils.lerp(
        emsGroupRef.current.position.x,
        ax,
        smooth
      );
      emsGroupRef.current.position.y = ay;
      emsGroupRef.current.position.z = THREE.MathUtils.lerp(
        emsGroupRef.current.position.z,
        az,
        smooth
      );
      emsGroupRef.current.rotation.y = THREE.MathUtils.lerp(
        emsGroupRef.current.rotation.y,
        choreography.ambulance.rotationY,
        smooth
      );
    }

    if (!animated) return;
    const t = clock.elapsedTime;
    const strobeOn = choreography.fireEngine.lightsActive;
    const pulseA = strobeOn ? (Math.sin(t * 7.5) > 0 ? 2.6 : 0.2) : 0.25;
    const pulseB = strobeOn ? (Math.sin(t * 7.5) <= 0 ? 2.4 : 0.2) : 0.25;
    if (fireBeaconRedRef.current) fireBeaconRedRef.current.emissiveIntensity = pulseA;
    if (fireBeaconAmberRef.current) fireBeaconAmberRef.current.emissiveIntensity = pulseB;
    if (emsBeaconRef.current) emsBeaconRef.current.emissiveIntensity = pulseB;
    if (ledStripRef.current) {
      ledStripRef.current.emissiveIntensity = 0.7 + 0.5 * Math.sin(t * 3.2);
    }
  });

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
              detail: `${room.label} — Redundant compute & telemetry rack`,
              status: 'Online • N+1 Nominal'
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
              detail: `${room.label} — Storage & SCADA historian rack`,
              status: 'Online • Nominal'
            }
          },
          {
            key: `console-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.command_console,
            pos: [cx, floor.elevationM, cz + 2.4],
            rot: Math.PI,
            meta: {
              label: 'Control Console',
              category: 'Data Operations',
              detail: `${room.label} — Operator SCADA workstation`,
              status: 'Active Telemetry'
            }
          }
        );
      } else if (t.includes('battery') || t.includes('assembly')) {
        list.push(
          {
            key: `cell-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.generator,
            pos: [cx - 3.6, floor.elevationM, cz - 1.5],
            rot: 0,
            meta: {
              label: l.includes('robot') ? 'Industrial Robot Controller' : 'Battery Assembly Cell',
              category: 'Manufacturing',
              detail: `${room.label} — High-voltage cell drive unit`,
              status: room.id === 201 ? 'Thermal Alarm (E-Stop)' : 'Automated Cycle'
            }
          },
          {
            key: `panel-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.relay_panel,
            pos: [cx + 3.8, floor.elevationM, cz - 1.5],
            rot: Math.PI * 0.5,
            meta: {
              label: 'Electrical Switchgear',
              category: 'Power Control',
              detail: `${room.label} — 480V motor control cabinet`,
              status: room.id === 201 ? 'Isolated' : 'Energized'
            }
          },
          {
            key: `drums-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.barrels_rail,
            pos: [cx + 3.2, floor.elevationM, cz + 2.4],
            rot: 0,
            meta: {
              label: 'Electrolyte & Coolant Bank',
              category: 'Material Supply',
              detail: `${room.label} — Containment manifold`,
              status: 'Sealed'
            }
          }
        );
      } else if (t.includes('chemical') || l.includes('chemical')) {
        list.push(
          {
            key: `chem-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.barrels_rail,
            pos: [cx - 2.8, floor.elevationM, cz],
            rot: 0,
            meta: {
              label: 'Chemical Storage Containment',
              category: 'Hazardous Material',
              detail: `${room.label} — Secondary spill bund rack`,
              status: room.id === 202 ? 'Smoke Venting Active' : 'Containment Nominal'
            }
          },
          {
            key: `cart-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.medical_cart,
            pos: [cx + 2.8, floor.elevationM, cz + 1.0],
            rot: 0,
            meta: {
              label: 'Lab Titration Cart',
              category: 'Chemical Lab',
              detail: `${room.label} — Mobile assay & sampling station`,
              status: 'Standby'
            }
          }
        );
      } else if (t.includes('utility') || t.includes('mech') || l.includes('pump')) {
        list.push(
          {
            key: `gen-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.generator,
            pos: [cx - 3.2, floor.elevationM, cz - 1.2],
            rot: 0,
            meta: {
              label: l.includes('pump') ? 'Fire Pump Drive Unit' : 'Switchgear Backup Generator',
              category: 'Critical Utility',
              detail: `${room.label} — Primary standby plant power`,
              status: 'Running • Nominal'
            }
          },
          {
            key: `relay-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.relay_panel,
            pos: [cx + 2.6, floor.elevationM, cz + 1.6],
            rot: Math.PI * 0.5,
            meta: {
              label: 'Electrical Switchgear',
              category: 'Power Distribution',
              detail: `${room.label} — Medium-voltage bus protection`,
              status: 'Energized'
            }
          },
          {
            key: `pipe-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.standpipe,
            pos: [cx + 0.2, floor.elevationM, cz - 2.4],
            rot: 0,
            meta: {
              label: 'High-Pressure Fire Riser',
              category: 'Suppression',
              detail: `${room.label} — Standpipe 165 PSI header`,
              status: 'Pressurized'
            }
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
            meta: {
              label: 'Control Console Desk',
              category: 'Command & Admin',
              detail: `${room.label} — Duty officer station`,
              status: 'Manned'
            }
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
              detail: `${room.label} — Live facility alarm feed`,
              status: 'Online'
            }
          },
          {
            key: `chair-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.office_chair,
            pos: [cx, floor.elevationM, cz - 1.3],
            rot: 0,
            meta: {
              label: 'Operator Workstation',
              category: 'Command',
              detail: room.label,
              status: 'Nominal'
            }
          },
          {
            key: `plant-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.potted_plant,
            pos: [cx + 3.8, floor.elevationM, cz - 1.8],
            rot: 0,
            meta: {
              label: 'Facility Interior Planter',
              category: 'Interior',
              detail: room.label,
              status: 'Nominal'
            }
          }
        );
      } else if (t.includes('careroom') || l.includes('medical')) {
        list.push(
          {
            key: `bed-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.medical_bed,
            pos: [cx - 2.0, floor.elevationM, cz],
            rot: Math.PI * 0.5,
            meta: {
              label: 'Trauma Triage Bed',
              category: 'Medical Room',
              detail: `${room.label} — Stabilization bay`,
              status: 'Ready • Clean'
            }
          },
          {
            key: `medkit-${room.id}`,
            spec: STATIC_MODEL_MANIFEST.medical_cart,
            pos: [cx + 2.0, floor.elevationM, cz + 0.8],
            rot: 0,
            meta: {
              label: 'Medical Kit & Trauma Cart',
              category: 'Medical Room',
              detail: `${room.label} — Defibrillator & O2 kit`,
              status: 'Stocked'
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
            detail: `${room.label} — High-bay pallet inventory`,
            status: 'Nominal'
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
          pos: [stair.position.x - 2.4, fl.elevationM, stair.position.y],
          rot: 0,
          scale: 0.85,
          meta: {
            label: 'SCBA & Fire Cabinet Station',
            category: 'Life Safety',
            detail: `${stair.label} • Level ${fl.label}`,
            status: 'Pressurized • Accessible'
          }
        });
      }
    }

    return list.slice(0, 64);
  }, [building.floors, building.rooms, building.staircases, visibleFloorIds]);

  return (
    <GlbErrorBoundary>
      <Suspense fallback={null}>
        <group name="static-glb-equipment">
          {/* Ground Exterior Emergency Bays, Parking Vehicles & Campus Assets — All auto-grounded */}
          {groundVisible && (
            <>
              <group
                ref={fireGroupRef}
                position={[
                  choreography.fireEngine.position[0],
                  choreography.fireEngine.position[1],
                  choreography.fireEngine.position[2]
                ]}
                rotation={[0, choreography.fireEngine.rotationY, 0]}
              >
                <GlbInstance
                  spec={STATIC_MODEL_MANIFEST.firetruck}
                  position={[0, 0, 0]}
                  rotationY={0}
                  scaleMultiplier={1.32}
                  meta={{
                    label: 'Fire Engine 1 (Pumper Apparatus)',
                    category: 'Emergency Fleet',
                    detail: 'South Staging Apron • 2,000 GPM Pump & Foam Unit',
                    status: choreography.fireEngine.pumpActive
                      ? 'Pumping 1,850 L/min • Hose Deployed'
                      : choreography.fireEngine.lightsActive
                        ? 'Dispatch Arriving • Staging'
                        : 'Standby'
                  }}
                />
                <mesh position={[0, 3.55, 1.5]}>
                  <boxGeometry args={[1.4, 0.26, 0.48]} />
                  <meshStandardMaterial
                    ref={fireBeaconRedRef}
                    color="#ef4444"
                    emissive="#ef4444"
                    emissiveIntensity={2.0}
                    toneMapped={false}
                  />
                </mesh>
                <mesh position={[0, 0.92, 3.9]}>
                  <boxGeometry args={[1.9, 0.3, 0.12]} />
                  <meshStandardMaterial
                    color="#fef9c3"
                    emissive="#fde047"
                    emissiveIntensity={choreography.fireEngine.lightsActive ? 1.8 : 0.4}
                    toneMapped={false}
                  />
                </mesh>
              </group>
              {choreography.fireEngine.hoseDeployedRatio > 0.02 && (
                <mesh
                  position={[
                    fp.x + 29,
                    bayY + 0.08,
                    fp.y + fp.heightM + 8.5 - 5.2 * choreography.fireEngine.hoseDeployedRatio
                  ]}
                >
                  <boxGeometry
                    args={[0.24, 0.1, 10.4 * choreography.fireEngine.hoseDeployedRatio]}
                  />
                  <meshStandardMaterial
                    color="#38bdf8"
                    emissive="#0284c7"
                    emissiveIntensity={0.4}
                  />
                </mesh>
              )}

              <group
                ref={emsGroupRef}
                position={[
                  choreography.ambulance.position[0],
                  choreography.ambulance.position[1],
                  choreography.ambulance.position[2]
                ]}
                rotation={[0, choreography.ambulance.rotationY, 0]}
              >
                <GlbInstance
                  spec={STATIC_MODEL_MANIFEST.ambulance}
                  position={[0, 0, 0]}
                  rotationY={0}
                  scaleMultiplier={1.3}
                  meta={{
                    label: 'EMS Rescue Ambulance 4',
                    category: 'Emergency Fleet',
                    detail: 'South Medical Triage Bay • ALS Trauma Support',
                    status:
                      choreography.stageLabel === 'MedicalHandover'
                        ? 'Patient Handover • Trauma Ready'
                        : choreography.ambulance.lightsActive
                          ? 'Reversing & Staging ALS'
                          : 'ALS Standby'
                  }}
                />
                <mesh position={[0, 3.5, 1.4]}>
                  <boxGeometry args={[1.25, 0.24, 0.4]} />
                  <meshStandardMaterial
                    ref={emsBeaconRef}
                    color="#f59e0b"
                    emissive="#f59e0b"
                    emissiveIntensity={1.8}
                    toneMapped={false}
                  />
                </mesh>
              </group>

              {/* West Employee & Hazmat Parking Vehicles aligned inside parking stalls */}
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.van}
                position={[fp.x - 14, roadY, fp.y + 13]}
                rotationY={Math.PI * 0.5}
                scaleMultiplier={1.22}
                meta={{
                  label: 'Hazmat Support Van',
                  category: 'Facility Fleet',
                  detail: 'West Parking Stall 01 • Gas Monitoring Gear',
                  status: 'Parked • Ready'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.sedan}
                position={[fp.x - 14, roadY, fp.y + 25]}
                rotationY={Math.PI * 0.5}
                scaleMultiplier={1.22}
                meta={{
                  label: 'Plant Safety Officer Vehicle',
                  category: 'Facility Fleet',
                  detail: 'West Parking Stall 03 • EHS Patrol Unit',
                  status: 'Parked'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.sedan}
                position={[fp.x - 14, roadY, fp.y + 37]}
                rotationY={Math.PI * 0.5}
                scaleMultiplier={1.22}
                meta={{
                  label: 'Engineering Shift Sedan',
                  category: 'Facility Fleet',
                  detail: 'West Parking Stall 05 • Visitor / Staff Bay',
                  status: 'Parked'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.van}
                position={[fp.x - 14, roadY, fp.y + 49]}
                rotationY={Math.PI * 0.5}
                scaleMultiplier={1.22}
                meta={{
                  label: 'Logistics Maintenance Van',
                  category: 'Facility Fleet',
                  detail: 'West Parking Stall 07 • Calibration Workshop',
                  status: 'Parked'
                }}
              />

              {/* Security Gatehouse Portal & Guardrails */}
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.security_gate}
                position={[fp.x - 16, roadY, fp.y + fp.heightM + 6.5]}
                rotationY={Math.PI * 0.5}
                meta={{
                  label: 'AMC-01 Main Security Portal',
                  category: 'Campus Access',
                  detail: 'South-West Arterial Gate • Automated Boom Barrier',
                  status: 'Emergency Override Open'
                }}
              />

              {/* East Freight Loading Dock & Service Waste Containment */}
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.dumpster_container}
                position={[fp.x + fp.widthM + 6.5, roadY, fp.y + 39]}
                rotationY={0}
                meta={{
                  label: 'Scrap & Industrial Roll-Off Container',
                  category: 'Service Yard',
                  detail: 'East Loading Dock Apron • Metal Swarf Containment',
                  status: 'Locked • 42% Capacity'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.waste_bin}
                position={[fp.x + fp.widthM + 4.0, apronY, fp.y + 45]}
                meta={{
                  label: 'Sorting Refuse Station',
                  category: 'Service Yard',
                  detail: 'East Loading Dock Yard • Segregated Packaging',
                  status: 'Nominal'
                }}
              />

              {/* Medical Triage Stretcher & Visitor Plaza Planters */}
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.medical_bed}
                position={[fp.x + fp.widthM - 12, bayY, fp.y + fp.heightM + 6.2]}
                rotationY={Math.PI * 0.5}
                meta={{
                  label: 'Mobile Trauma Stretcher',
                  category: 'EMS Triage',
                  detail: 'Exterior Ambulance Staging Bay',
                  status: 'Sanitized • Ready'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.potted_plant}
                position={[fp.x + 12, apronY, fp.y - 3.0]}
                meta={{
                  label: 'Reception Plaza Planter',
                  category: 'Campus Landscaping',
                  detail: 'North Reception Entrance Walkway',
                  status: 'Nominal'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.potted_plant}
                position={[fp.x + 20, apronY, fp.y - 3.0]}
                meta={{
                  label: 'Reception Plaza Planter',
                  category: 'Campus Landscaping',
                  detail: 'North Reception Entrance Walkway',
                  status: 'Nominal'
                }}
              />

              {/* Cones & Fence Rails */}
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.safety_cone}
                position={[fp.x + 34, apronY, fp.y + fp.heightM + 4.4]}
                meta={{
                  label: 'Exclusion Zone Cone',
                  category: 'Perimeter Safety',
                  detail: 'Fire Apparatus Staging Boundary',
                  status: 'Active Cordon'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.safety_cone}
                position={[fp.x + 14, apronY, fp.y + fp.heightM + 4.4]}
                meta={{
                  label: 'Exclusion Zone Cone',
                  category: 'Perimeter Safety',
                  detail: 'Fire Apparatus Staging Boundary',
                  status: 'Active Cordon'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.fence_rail}
                position={[fp.x + 48, apronY, fp.y + fp.heightM + 4.2]}
                rotationY={0}
                meta={{
                  label: 'Safety Pedestrian Barrier',
                  category: 'Perimeter Safety',
                  detail: 'South Command Curb Line',
                  status: 'Secured'
                }}
              />
            </>
          )}

          {/* Top Mechanical Level M Penthouse & Rooftop HVAC / Cooling Towers / Comms */}
          {roofVisible && topFloor && (
            <>
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.generator}
                position={[roofFp.x + roofFp.widthM - 16, topFloor.elevationM, roofFp.y + 12]}
                rotationY={Math.PI * 0.5}
                meta={{
                  label: 'Level M Standby Diesel Generator 2MW',
                  category: 'Mechanical Plant',
                  detail: 'Level M East Bay • Emergency Life-Safety Power',
                  status: 'Running Under Load'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.hvac_chiller}
                position={[roofFp.x + roofFp.widthM - 32, topFloor.elevationM, roofFp.y + 13]}
                rotationY={0}
                meta={{
                  label: 'Centrifugal HVAC Chiller A',
                  category: 'Mechanical / HVAC',
                  detail: 'Level M Chiller Plant • Cleanroom Glycol Loop',
                  status: 'Active Cooling'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.cooling_tower}
                position={[roofFp.x + roofFp.widthM - 48, topFloor.elevationM, roofFp.y + 12]}
                rotationY={0}
                meta={{
                  label: 'Cooling Tower Exhaust Stack',
                  category: 'Mechanical / HVAC',
                  detail: 'Level M Heat Rejection Bank',
                  status: 'Fans Running 82%'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.air_duct_elbow}
                position={[roofFp.x + roofFp.widthM - 40, topFloor.elevationM, roofFp.y + 17]}
                rotationY={Math.PI * 0.5}
                meta={{
                  label: 'Main HVAC Supply Duct Trunk',
                  category: 'Mechanical / HVAC',
                  detail: 'Level M Air Handling Distribution',
                  status: 'Smoke Damper Armed'
                }}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.satellite_dish}
                position={[roofFp.x + 14, topFloor.elevationM, roofFp.y + 12]}
                rotationY={Math.PI * 0.35}
                meta={{
                  label: 'Emergency SatCom Telemetry Uplink',
                  category: 'Communications',
                  detail: 'Level M West Roof Platform • Redundant EOC Link',
                  status: 'Lock Acquired'
                }}
              />
              <mesh
                position={[roofFp.x + roofFp.widthM - 16, topFloor.elevationM + 1.5, roofFp.y + 12]}
              >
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
