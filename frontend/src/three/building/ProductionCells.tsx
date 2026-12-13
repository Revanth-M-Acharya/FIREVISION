import { memo, useMemo, useRef } from 'react';
import { useFrame, type ThreeEvent } from '@react-three/fiber';
import * as THREE from 'three';
import { getSharedBuildingMaterials } from '../../materials/buildingMaterials';
import { useUiStore } from '../../state/useUiStore';
import type { BuildingModel, HoverObjectMetadata } from '../../types/snapshot';

interface ProductionCellsProps {
  readonly building: BuildingModel;
  readonly selectedFloorId: number;
  readonly floorIsolationOnly: boolean;
  readonly animated: boolean;
}

/**
 * Engineered manufacturing lines and cells cleanly grouped per department:
 * conveyors, articulated robotics arms, packaging arches, CNC enclosures,
 * chemical mixing vessels, AGVs, and catwalk pipe bridges.
 */
export const ProductionCells = memo(function ProductionCells({
  building,
  selectedFloorId,
  floorIsolationOnly,
  animated
}: ProductionCellsProps) {
  const mats = useMemo(() => getSharedBuildingMaterials(), []);
  const setHoveredObject = useUiStore((s) => s.setHoveredObject);
  const robotArmRefs = useRef<Array<THREE.Group | null>>([]);

  const visibleFloors = useMemo(
    () => new Set(floorIsolationOnly ? [selectedFloorId] : building.floors.map((f) => f.id)),
    [building.floors, floorIsolationOnly, selectedFloorId]
  );

  const hover = (meta: HoverObjectMetadata) => ({
    onPointerOver: (e: ThreeEvent<PointerEvent>) => {
      e.stopPropagation();
      setHoveredObject(meta);
    },
    onPointerOut: (e: ThreeEvent<PointerEvent>) => {
      e.stopPropagation();
      setHoveredObject(null);
    }
  });

  useFrame(({ clock }) => {
    if (!animated) return;
    const t = clock.elapsedTime;
    robotArmRefs.current.forEach((grp, idx) => {
      if (grp) {
        grp.rotation.y = Math.sin(t * 0.9 + idx * 1.4) * 0.48;
      }
    });
  });

  const f0 = building.floors[0]?.elevationM ?? 0;
  const f1 = building.floors[1]?.elevationM ?? 6.8;
  const f2 = building.floors[2]?.elevationM ?? 13.2;
  const fm = building.floors[3]?.elevationM ?? 18.8;

  return (
    <group name="production-cells">
      {/* Ground Floor Industrial Bays (Loading Dock, Pump Room, Switchgear, Warehouse) */}
      {visibleFloors.has(1) && (
        <group position={[0, f0, 0]}>
          {/* Autonomous AGV Units in Warehouse / Storage */}
          {(
            [
              [114, 58],
              [126, 66]
            ] as const
          ).map(([ax, az], i) => (
            <group
              key={`agv-${i}`}
              position={[ax, 0.25, az]}
              {...hover({
                label: `Autonomous AGV-0${i + 1}`,
                category: 'Autonomous Warehouse & Storage',
                detail: 'Heavy pallet material transport unit',
                status: 'Yielding / Held'
              })}
            >
              <mesh material={mats.safetyYellowMat} castShadow>
                <boxGeometry args={[2.2, 0.45, 1.5]} />
              </mesh>
              <mesh position={[0, 0.36, 0]} material={mats.portalBeamMat}>
                <cylinderGeometry args={[0.25, 0.25, 0.28, 12]} />
              </mesh>
            </group>
          ))}

          {/* High-Pressure Fire Pumps inside Pump Room */}
          {[60, 68].map((px, i) => (
            <group
              key={`pump-${i}`}
              position={[px, 0.7, 64]}
              {...hover({
                label: `Main Fire Pump P-0${i + 1}`,
                category: 'Fire Pump Room',
                detail: 'Diesel/Electric booster supplying sprinkler risers',
                status: 'Active Pressure 8.2 bar'
              })}
            >
              <mesh material={mats.doorFireMat} castShadow>
                <cylinderGeometry args={[0.7, 0.7, 2.2, 14]} />
              </mesh>
              <mesh
                position={[0, 0.85, 0]}
                rotation={[0, 0, Math.PI / 2]}
                material={mats.industrialPipeMat}
              >
                <cylinderGeometry args={[0.28, 0.28, 2.8, 10]} />
              </mesh>
            </group>
          ))}
        </group>
      )}

      {/* Level 1 Heavy Manufacturing: Production Lines A/B, Battery Assembly Robots, Machine Shop, Catwalk */}
      {visibleFloors.has(2) && (
        <group position={[0, f1, 0]}>
          {/* Production Line A & B Motorized Conveyors */}
          {[
            { id: 'A', x: 84, z: 18, dept: 'Production Line A' },
            { id: 'B', x: 120, z: 18, dept: 'Production Line B & Packaging' }
          ].map((line) => (
            <group
              key={`line-${line.id}`}
              position={[line.x, 0, line.z]}
              {...hover({
                label: `Assembly Conveyor Line ${line.id}`,
                category: line.dept,
                detail: 'Automated battery-pack transfer & sealing line',
                status: 'Paused (Safety Interlock)'
              })}
            >
              <mesh position={[0, 0.95, 0]} material={mats.portalBeamMat} castShadow receiveShadow>
                <boxGeometry args={[24, 0.35, 2.6]} />
              </mesh>
              {[-9, -3, 3, 9].map((legX) => (
                <mesh key={`leg-${legX}`} position={[legX, 0.48, 0]} material={mats.catwalkMat}>
                  <boxGeometry args={[0.35, 0.95, 2.2]} />
                </mesh>
              ))}
              {[-8, -2, 4, 9].map((trayX) => (
                <mesh
                  key={`tray-${trayX}`}
                  position={[trayX, 1.32, 0]}
                  material={mats.safetyYellowMat}
                  castShadow
                >
                  <boxGeometry args={[1.8, 0.38, 1.5]} />
                </mesh>
              ))}
            </group>
          ))}

          {/* Battery Assembly Articulated Robot Cells */}
          {(
            [
              [14, 60],
              [24, 60],
              [34, 60],
              [62, 62],
              [74, 62]
            ] as const
          ).map(([rx, rz], idx) => (
            <group
              key={`robot-${idx}`}
              position={[rx, 0, rz]}
              {...hover({
                label: `Battery Assembly Robot R-${idx + 1}`,
                category: idx < 3 ? 'Battery Manufacturing' : 'Assembly Hall & Machine Shop',
                detail: '6-DOF precision cell stacking & laser weld gantry',
                status: idx < 3 ? 'Emergency E-Stop Active' : 'Standby'
              })}
            >
              {/* Safety Fence Posts */}
              <mesh position={[0, 0.08, 0]} material={mats.safetyYellowMat}>
                <boxGeometry args={[5.4, 0.14, 5.4]} />
              </mesh>
              {/* Robot Pedestal */}
              <mesh position={[0, 0.75, 0]} material={mats.portalBeamMat} castShadow>
                <cylinderGeometry args={[0.75, 0.95, 1.5, 12]} />
              </mesh>
              {/* Articulated Rotating Arm Assembly */}
              <group
                ref={(el) => {
                  robotArmRefs.current[idx] = el;
                }}
                position={[0, 1.5, 0]}
              >
                <mesh
                  position={[0, 1.1, 0]}
                  rotation={[0.25, 0, 0]}
                  material={mats.safetyYellowMat}
                  castShadow
                >
                  <boxGeometry args={[0.55, 2.4, 0.55]} />
                </mesh>
                <mesh
                  position={[0, 2.25, 1.1]}
                  rotation={[Math.PI * 0.42, 0, 0]}
                  material={mats.catwalkMat}
                  castShadow
                >
                  <boxGeometry args={[0.4, 2.0, 0.4]} />
                </mesh>
              </group>
            </group>
          ))}

          {/* Elevated Inspection Steel Catwalk overlooking Production Line A/B */}
          <group
            position={[102, 3.2, 31]}
            {...hover({
              label: 'Production Mezzanine Catwalk',
              category: 'Production Line A / B',
              detail: 'Elevated inspection & maintenance walkway',
              status: 'Clear'
            })}
          >
            <mesh material={mats.catwalkMat} receiveShadow>
              <boxGeometry args={[68, 0.22, 3.2]} />
            </mesh>
            <mesh position={[0, 0.65, -1.5]} material={mats.steelRailingMat}>
              <boxGeometry args={[68, 0.08, 0.08]} />
            </mesh>
            <mesh position={[0, 0.65, 1.5]} material={mats.steelRailingMat}>
              <boxGeometry args={[68, 0.08, 0.08]} />
            </mesh>
          </group>
        </group>
      )}

      {/* Level 2 Research, Chemical Mixing Vessels & SCADA Line */}
      {visibleFloors.has(3) && (
        <group position={[0, f2, 0]}>
          {[84, 92, 99].map((vx, idx) => (
            <group
              key={`vessel-${idx}`}
              position={[vx, 1.4, 18]}
              {...hover({
                label: `Chemical Synthesis Vessel CV-0${idx + 1}`,
                category: 'Battery & Electronics Lab',
                detail: 'Electrolyte formulation reactor tank',
                status: 'Isolation Valves Shut'
              })}
            >
              <mesh material={mats.industrialPipeMat} castShadow>
                <cylinderGeometry args={[1.1, 1.1, 2.8, 16]} />
              </mesh>
            </group>
          ))}
        </group>
      )}

      {/* Level M Mechanical Penthouse Pipe Headers & Compressed Air Plant */}
      {visibleFloors.has(4) && (
        <group position={[0, fm, 0]}>
          {[28, 34].map((pz, i) => (
            <mesh
              key={`pipe-main-${i}`}
              position={[68, 2.2, pz]}
              rotation={[0, 0, Math.PI / 2]}
              material={mats.industrialPipeMat}
              {...hover({
                label: `Main Chilled Water & Air Header M-0${i + 1}`,
                category: 'Pipe Network & HVAC',
                detail: 'Primary distribution trunk serving Level 1 & 2',
                status: 'Nominal Flow'
              })}
            >
              <cylinderGeometry args={[0.48, 0.48, 96, 12]} />
            </mesh>
          ))}
        </group>
      )}
    </group>
  );
});
