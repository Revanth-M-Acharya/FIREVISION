import { memo, useRef } from 'react';
import { useFrame } from '@react-three/fiber';
import * as THREE from 'three';
import type { DynamicBuildingFireState } from '../../simulation/DynamicBuildingFireEngine';
import { useUiStore } from '../../state/useUiStore';

interface DynamicBuildingSystemsProps {
  readonly state: DynamicBuildingFireState;
  readonly selectedFloorId: number;
  readonly floorIsolationOnly: boolean;
  readonly animated: boolean;
}

export const DynamicBuildingSystems = memo(function DynamicBuildingSystems({
  state,
  selectedFloorId,
  floorIsolationOnly,
  animated
}: DynamicBuildingSystemsProps) {
  const setHoveredObject = useUiStore((s) => s.setHoveredObject);
  const sprayRefs = useRef<Array<THREE.Mesh | null>>([]);
  const strobeRefs = useRef<Array<THREE.MeshStandardMaterial | null>>([]);

  useFrame(({ clock }) => {
    if (!animated) return;
    const t = clock.elapsedTime;
    const pulse = 0.85 + 0.15 * Math.sin(t * 11.0);
    for (const m of sprayRefs.current) {
      if (m) {
        m.scale.set(pulse, 1, pulse);
      }
    }
    const strobe = 0.25 + 0.75 * Math.max(0, Math.sin(t * 6.2));
    for (const mat of strobeRefs.current) {
      if (mat) {
        mat.emissiveIntensity = strobe * 2.4;
      }
    }
  });

  const showFloor2 = !floorIsolationOnly || selectedFloorId === 2;
  const showRoof = !floorIsolationOnly || selectedFloorId === 4;

  return (
    <group name="dynamic-building-systems">
      {/* Active Sprinkler Spray Cones on Level 1 (FloorId 2) */}
      {showFloor2 &&
        state.sprinklers.map((spr, idx) =>
          spr.active ? (
            <mesh
              key={spr.id}
              ref={(el) => {
                sprayRefs.current[idx] = el;
              }}
              position={[spr.position.x, spr.position.y - 1.8, spr.position.z]}
              onPointerOver={(e) => {
                e.stopPropagation();
                setHoveredObject({
                  label: `Deluge Sprinkler (${spr.id.toUpperCase()})`,
                  category: 'Active Suppression',
                  detail: `Room ${spr.roomId} • Discharge ${spr.flowLpm} L/min`,
                  status: 'Discharging'
                });
              }}
              onPointerOut={(e) => {
                e.stopPropagation();
                setHoveredObject(null);
              }}
            >
              <coneGeometry args={[3.4, 3.6, 16, 1, true]} />
              <meshStandardMaterial
                color="#38bdf8"
                emissive="#0284c7"
                emissiveIntensity={0.35}
                transparent
                opacity={0.22}
                side={THREE.DoubleSide}
                depthWrite={false}
              />
            </mesh>
          ) : null
        )}

      {/* Dynamic Fire Doors */}
      {showFloor2 &&
        state.fireDoors.map((fd) => (
          <mesh
            key={fd.id}
            position={[fd.position.x, fd.position.y + 1.4, fd.position.z]}
            onPointerOver={(e) => {
              e.stopPropagation();
              setHoveredObject({
                label: fd.label,
                category: 'Compartmentation',
                detail: fd.closed
                  ? 'Magnetic hold-open released; thermal barrier sealed'
                  : 'Door open for egress',
                status: fd.closed ? 'Sealed Closed' : 'Open'
              });
            }}
            onPointerOut={(e) => {
              e.stopPropagation();
              setHoveredObject(null);
            }}
          >
            <boxGeometry args={[2.8, 2.8, 0.22]} />
            <meshStandardMaterial
              color={fd.closed ? '#991b1b' : '#2e8b57'}
              emissive={fd.closed ? '#7f1d1d' : '#14532d'}
              emissiveIntensity={0.45}
              transparent
              opacity={fd.closed ? 0.88 : 0.35}
            />
          </mesh>
        ))}

      {/* Positive-Pressure Stairwell Indicators (+35 Pa) */}
      {state.pressurizedStairwells && showFloor2 && (
        <mesh
          position={[70, 7.0, 41]}
          rotation={[-Math.PI / 2, 0, 0]}
          onPointerOver={(e) => {
            e.stopPropagation();
            setHoveredObject({
              label: 'Pressurized Stairwell Core B',
              category: 'Smoke Control',
              detail: `+${state.stairwellPressurePa} Pa positive pressure airlock`,
              status: 'Pressurized'
            });
          }}
          onPointerOut={(e) => {
            e.stopPropagation();
            setHoveredObject(null);
          }}
        >
          <ringGeometry args={[3.1, 3.6, 24]} />
          <meshStandardMaterial
            color="#38bdf8"
            emissive="#0ea5e9"
            emissiveIntensity={0.9}
            transparent
            opacity={0.75}
          />
        </mesh>
      )}

      {/* Level M Smoke Extraction Indicator */}
      {state.smokeExtractionActive && showRoof && (
        <mesh
          position={[88, 21.8, 34]}
          onPointerOver={(e) => {
            e.stopPropagation();
            setHoveredObject({
              label: 'Roof Smoke Extraction Fan Bank',
              category: 'HVAC Smoke Control',
              detail: `Exhaust rate ${state.extractionCfm.toLocaleString()} CFM`,
              status: 'Active Exhaust'
            });
          }}
          onPointerOut={(e) => {
            e.stopPropagation();
            setHoveredObject(null);
          }}
        >
          <cylinderGeometry args={[2.2, 2.2, 1.2, 16]} />
          <meshStandardMaterial
            color="#94a3b8"
            emissive="#0ea5e9"
            emissiveIntensity={0.65}
            transparent
            opacity={0.8}
          />
        </mesh>
      )}
      {/* Emergency Flashing Strobe Beacons on Level 1 Corridors */}
      {showFloor2 &&
        state.pressurizedStairwells &&
        [
          [34, 11.5, 35],
          [70, 11.5, 38],
          [108, 11.5, 72]
        ].map(([x, y, z], sIdx) => (
          <mesh key={`strobe-${sIdx}`} position={[x!, y!, z!]}>
            <sphereGeometry args={[0.35, 8, 8]} />
            <meshStandardMaterial
              ref={(el) => {
                strobeRefs.current[sIdx] = el;
              }}
              color="#ef4444"
              emissive="#dc2626"
              emissiveIntensity={1.5}
            />
          </mesh>
        ))}
    </group>
  );
});
