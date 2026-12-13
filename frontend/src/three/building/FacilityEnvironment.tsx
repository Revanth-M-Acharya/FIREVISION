import { memo, useEffect, useMemo, useRef } from 'react';
import * as THREE from 'three';
import {
  createAsphaltTexture,
  createConcreteMicroBumpTexture
} from '../../assets/proceduralTextures';
import { useUiStore } from '../../state/useUiStore';
import type { BuildingModel, HoverObjectMetadata } from '../../types/snapshot';

interface FacilityEnvironmentProps {
  readonly building: BuildingModel;
}

/**
 * Full-scale industrial manufacturing campus around ASTRAFORGE AMC-01 (140m x 84m):
 * visitor & employee parking, truck yard, loading docks, substation, generator yard,
 * water tanks, overhead pipe bridges, road network, landscaping, helipad,
 * hydrants, muster points, waste area, and street lighting.
 */
export const FacilityEnvironment = memo(function FacilityEnvironment({
  building
}: FacilityEnvironmentProps) {
  const setHoveredObject = useUiStore((s) => s.setHoveredObject);
  const groundFloor = building.floors[0];
  const fp = groundFloor?.footprint ?? { x: 0, y: 0, widthM: 140, heightM: 84 };
  const cx = fp.x + fp.widthM / 2;
  const cz = fp.y + fp.heightM / 2;

  const asphaltTex = useMemo(() => createAsphaltTexture(), []);
  const concreteBump = useMemo(() => createConcreteMicroBumpTexture(), []);
  const laneRef = useRef<THREE.InstancedMesh>(null);
  const laneGeo = useMemo(() => new THREE.BoxGeometry(3.2, 0.015, 0.22), []);
  const laneMat = useMemo(
    () =>
      new THREE.MeshStandardMaterial({
        color: '#d97706',
        roughness: 0.6,
        polygonOffset: true,
        polygonOffsetFactor: -1,
        polygonOffsetUnits: -1
      }),
    []
  );

  useEffect(() => {
    const inst = laneRef.current;
    if (!inst) return;
    const dummy = new THREE.Object3D();
    for (let idx = 0; idx < 30; idx += 1) {
      dummy.position.set(fp.x - 28 + idx * 6.8, -0.172, fp.y + fp.heightM + 13.5);
      dummy.updateMatrix();
      inst.setMatrixAt(idx, dummy.matrix);
    }
    inst.instanceMatrix.needsUpdate = true;
  }, [fp.x, fp.y, fp.heightM]);

  useEffect(() => {
    return () => {
      asphaltTex.dispose();
      concreteBump.dispose();
      laneGeo.dispose();
      laneMat.dispose();
    };
  }, [asphaltTex, concreteBump, laneGeo, laneMat]);

  const hoverProps = (meta: HoverObjectMetadata) => ({
    onPointerOver: (e: { stopPropagation: () => void }) => {
      e.stopPropagation();
      setHoveredObject(meta);
    },
    onPointerOut: (e: { stopPropagation: () => void }) => {
      e.stopPropagation();
      setHoveredObject(null);
    }
  });

  const parkingStalls = useMemo(() => [-32, -26, -20, -14, -8, -2, 4, 10, 16, 22, 28, 34], []);

  const treeCoords = useMemo(
    () =>
      [
        [fp.x - 24, fp.y - 10],
        [fp.x - 24, fp.y + 18],
        [fp.x - 24, fp.y + 46],
        [fp.x - 24, fp.y + 74],
        [fp.x + fp.widthM + 26, fp.y - 10],
        [fp.x + fp.widthM + 26, fp.y + 24],
        [fp.x + fp.widthM + 26, fp.y + 62],
        [fp.x + 20, fp.y - 14],
        [fp.x + 56, fp.y - 14],
        [fp.x + 92, fp.y - 14],
        [fp.x + 124, fp.y - 14]
      ] as const,
    [fp.widthM, fp.x, fp.y]
  );

  const streetLights = useMemo(
    () =>
      [
        [fp.x - 8, fp.y + fp.heightM + 18],
        [fp.x + 30, fp.y + fp.heightM + 18],
        [fp.x + 70, fp.y + fp.heightM + 18],
        [fp.x + 110, fp.y + fp.heightM + 18],
        [fp.x + fp.widthM + 8, fp.y + fp.heightM + 18],
        [fp.x - 26, fp.y + 16],
        [fp.x - 26, fp.y + 58]
      ] as const,
    [fp.heightM, fp.widthM, fp.x, fp.y]
  );

  return (
    <group name="facility-environment">
      {/* Ground Industrial Campus Terrain Pad (236m x 172m) */}
      <mesh position={[cx, -0.34, cz + 2]} receiveShadow>
        <boxGeometry args={[fp.widthM + 96, 0.2, fp.heightM + 88]} />
        <meshStandardMaterial
          color="#0c0e13"
          bumpMap={concreteBump}
          bumpScale={0.025}
          roughness={0.94}
          metalness={0.04}
        />
      </mesh>

      {/* Building Concrete Sidewalk Apron */}
      <mesh position={[cx, -0.2, cz]} receiveShadow>
        <boxGeometry args={[fp.widthM + 10, 0.12, fp.heightM + 10]} />
        <meshStandardMaterial
          color="#242934"
          bumpMap={concreteBump}
          bumpScale={0.02}
          roughness={0.85}
          metalness={0.08}
        />
      </mesh>

      {/* Multi-Lane Perimeter Arterial Road & Service Loop */}
      <mesh position={[cx, -0.22, fp.y + fp.heightM + 13.5]} receiveShadow>
        <boxGeometry args={[fp.widthM + 78, 0.08, 15]} />
        <meshStandardMaterial map={asphaltTex} roughness={0.92} metalness={0.06} />
      </mesh>
      <mesh position={[fp.x + fp.widthM + 15, -0.22, cz + 4]} receiveShadow>
        <boxGeometry args={[14, 0.08, fp.heightM + 40]} />
        <meshStandardMaterial map={asphaltTex} roughness={0.92} metalness={0.06} />
      </mesh>
      <mesh position={[cx, -0.22, fp.y - 12]} receiveShadow>
        <boxGeometry args={[fp.widthM + 64, 0.08, 10]} />
        <meshStandardMaterial map={asphaltTex} roughness={0.92} metalness={0.06} />
      </mesh>

      {/* Road Dashed Markings (Instanced single draw call) */}
      <instancedMesh ref={laneRef} args={[laneGeo, laneMat, 30]} />

      {/* Fire Engine Staging Bay + EMS Ambulance Bay */}
      <mesh position={[fp.x + 24, -0.175, fp.y + fp.heightM + 8.5]} receiveShadow>
        <boxGeometry args={[18, 0.04, 6.4]} />
        <meshStandardMaterial color="#3b1212" roughness={0.78} />
      </mesh>
      <mesh position={[fp.x + fp.widthM - 24, -0.175, fp.y + fp.heightM + 8.5]} receiveShadow>
        <boxGeometry args={[16, 0.04, 6.4]} />
        <meshStandardMaterial color="#12281c" roughness={0.78} />
      </mesh>

      {/* Raised Concrete Road Curbs, Crosswalks, Drainage & Jersey Barriers */}
      <mesh position={[cx, -0.12, fp.y + fp.heightM + 5.2]} receiveShadow>
        <boxGeometry args={[fp.widthM + 70, 0.16, 0.45]} />
        <meshStandardMaterial color="#3a414e" roughness={0.85} />
      </mesh>
      {[-52, -38, -24, 24, 38, 52].map((dx, i) => (
        <mesh
          key={`jersey-${i}`}
          position={[cx + dx, 0.3, fp.y + fp.heightM + 4.8]}
          castShadow
          receiveShadow
        >
          <boxGeometry args={[5.5, 0.85, 0.65]} />
          <meshStandardMaterial color="#4b5563" roughness={0.85} />
        </mesh>
      ))}
      {[-4, -2, 0, 2, 4].map((off, idx) => (
        <mesh key={`xwalk-${idx}`} position={[cx + off, -0.17, fp.y + fp.heightM + 9.2]}>
          <boxGeometry args={[0.9, 0.015, 4.4]} />
          <meshStandardMaterial color="#e5e7eb" roughness={0.7} />
        </mesh>
      ))}
      {[fp.x + 18, fp.x + 70, fp.x + 122].map((dx, idx) => (
        <mesh key={`drain-${idx}`} position={[dx, -0.17, fp.y + fp.heightM + 6.0]}>
          <boxGeometry args={[2.2, 0.02, 0.9]} />
          <meshStandardMaterial color="#1f2937" roughness={0.5} metalness={0.85} />
        </mesh>
      ))}

      {/* West Employee Parking Lot + Visitor Plaza */}
      <mesh position={[fp.x - 14, -0.22, cz]} receiveShadow>
        <boxGeometry args={[15, 0.06, fp.heightM - 4]} />
        <meshStandardMaterial color="#171b22" roughness={0.9} />
      </mesh>
      {parkingStalls.map((offset, idx) => (
        <mesh key={`stall-${idx}`} position={[fp.x - 14, -0.18, cz + offset]}>
          <boxGeometry args={[10, 0.01, 0.16]} />
          <meshStandardMaterial color="#475569" roughness={0.7} />
        </mesh>
      ))}

      {/* East Freight Loading Docks & Truck Shipping Apron */}
      <mesh
        position={[fp.x + fp.widthM + 6.5, 0.25, fp.y + 18]}
        castShadow
        receiveShadow
        {...hoverProps({
          label: 'East Freight Loading Docks 1–4',
          category: 'Logistics & Shipping Yard',
          detail: 'High-bay semitrailer docks serving Autonomous Warehouse',
          status: 'Dock Bays 2 & 3 Active'
        })}
      >
        <boxGeometry args={[8.5, 0.9, 24]} />
        <meshStandardMaterial color="#2b313e" roughness={0.82} metalness={0.22} />
      </mesh>

      {/* Overhead Industrial Pipe Bridge */}
      <group
        position={[fp.x + fp.widthM - 2, 0, fp.y + 54]}
        {...hoverProps({
          label: 'Overhead Pipe Bridge EB-01',
          category: 'Plant Utility',
          detail: 'Chilled water, compressed air & nitrogen trunk to Main Plant',
          status: 'Nominal Pressure'
        })}
      >
        <mesh position={[7.5, 5.2, 0]} castShadow>
          <boxGeometry args={[15, 0.65, 3.0]} />
          <meshStandardMaterial color="#475569" metalness={0.74} roughness={0.34} />
        </mesh>
        <mesh position={[14, 2.6, -1.1]} castShadow>
          <cylinderGeometry args={[0.22, 0.22, 5.4, 8]} />
          <meshStandardMaterial color="#334155" metalness={0.7} roughness={0.4} />
        </mesh>
        <mesh position={[14, 2.6, 1.1]} castShadow>
          <cylinderGeometry args={[0.22, 0.22, 5.4, 8]} />
          <meshStandardMaterial color="#334155" metalness={0.7} roughness={0.4} />
        </mesh>
      </group>

      {/* High-Voltage Substation & Twin Industrial Water Storage Tanks (North-East Yard) */}
      <group
        position={[fp.x + fp.widthM + 14, 0, fp.y + 6]}
        {...hoverProps({
          label: '13.8kV Primary Substation & Transformer Yard',
          category: 'Electrical Distribution',
          detail: '3x 15MVA step-down transformers powering AMC-01',
          status: 'Energized (Main Breaker Closed)'
        })}
      >
        {[-4, 0, 4].map((tz, i) => (
          <mesh key={`xfmr-${i}`} position={[0, 1.4, tz]} castShadow receiveShadow>
            <boxGeometry args={[4.8, 2.8, 2.8]} />
            <meshStandardMaterial color="#374151" roughness={0.48} metalness={0.58} />
          </mesh>
        ))}
      </group>

      <group
        position={[fp.x + fp.widthM + 16, 0, fp.y + 64]}
        {...hoverProps({
          label: 'Fire Suppression Water Storage Tanks (T-101 / T-102)',
          category: 'Fire Water Supply',
          detail: '2x 250,000L dedicated sprinkler reserve tanks',
          status: 'Level 98% • Ready'
        })}
      >
        {[-3.6, 3.6].map((tz, i) => (
          <mesh key={`tank-${i}`} position={[0, 3.2, tz]} castShadow receiveShadow>
            <cylinderGeometry args={[2.8, 2.8, 6.4, 20]} />
            <meshStandardMaterial color="#475569" roughness={0.38} metalness={0.62} />
          </mesh>
        ))}
      </group>

      {/* Elevated Helipad (North-West Campus Apron) */}
      <group
        position={[fp.x - 16, -0.1, fp.y - 22]}
        {...hoverProps({
          label: 'Emergency MedEvac Helipad (PAD-H1)',
          category: 'Aviation & Emergency',
          detail: 'Illuminated rotorcraft landing zone for critical trauma evacuation',
          status: 'Clear • Perimeter Lit'
        })}
      >
        <mesh receiveShadow>
          <cylinderGeometry args={[8.5, 9.2, 0.35, 24]} />
          <meshStandardMaterial color="#1f2530" roughness={0.82} />
        </mesh>
        <mesh position={[0, 0.19, 0]} rotation={[-Math.PI / 2, 0, 0]}>
          <ringGeometry args={[6.4, 7.0, 32]} />
          <meshStandardMaterial color="#eab308" emissive="#ca8a04" emissiveIntensity={0.45} />
        </mesh>
        <mesh position={[-1.6, 0.2, 0]}>
          <boxGeometry args={[0.8, 0.04, 4.6]} />
          <meshStandardMaterial color="#f8fafc" />
        </mesh>
        <mesh position={[1.6, 0.2, 0]}>
          <boxGeometry args={[0.8, 0.04, 4.6]} />
          <meshStandardMaterial color="#f8fafc" />
        </mesh>
        <mesh position={[0, 0.2, 0]}>
          <boxGeometry args={[3.2, 0.04, 0.8]} />
          <meshStandardMaterial color="#f8fafc" />
        </mesh>
      </group>

      {/* 6 Campus Fire Hydrants */}
      {(
        [
          [fp.x + 28, fp.y + fp.heightM + 4.0],
          [fp.x + 70, fp.y + fp.heightM + 4.0],
          [fp.x + 114, fp.y + fp.heightM + 4.0],
          [fp.x + 28, fp.y - 4.0],
          [fp.x + 70, fp.y - 4.0],
          [fp.x + 114, fp.y - 4.0]
        ] as const
      ).map(([hx, hz], idx) => (
        <group
          key={`hydrant-${idx}`}
          position={[hx, -0.14, hz]}
          {...hoverProps({
            label: `Campus Fire Hydrant FH-0${idx + 1}`,
            category: 'Suppression Water Loop',
            detail: 'High-flow yard hydrant on 10-bar ring main',
            status: 'Pressurized'
          })}
        >
          <mesh position={[0, 0.52, 0]} castShadow>
            <cylinderGeometry args={[0.2, 0.24, 1.04, 10]} />
            <meshStandardMaterial color="#b91c1c" roughness={0.35} metalness={0.4} />
          </mesh>
          <mesh position={[0, 0.76, 0]} rotation={[0, 0, Math.PI * 0.5]}>
            <cylinderGeometry args={[0.11, 0.11, 0.56, 8]} />
            <meshStandardMaterial color="#d1d5db" roughness={0.3} metalness={0.8} />
          </mesh>
        </group>
      ))}

      {/* Emergency Assembly / Muster Point */}
      <group
        position={[fp.x + fp.widthM + 14, -0.16, fp.y - 12]}
        {...hoverProps({
          label: 'Emergency Assembly Point (Muster Zone A)',
          category: 'Site Evacuation',
          detail: 'Primary shift headcount & triage staging zone',
          status: 'Safe • Upwind'
        })}
      >
        <mesh receiveShadow>
          <boxGeometry args={[12.0, 0.08, 9.0]} />
          <meshStandardMaterial color="#142d20" roughness={0.82} />
        </mesh>
        <mesh position={[0, 1.8, -3.5]}>
          <cylinderGeometry args={[0.1, 0.1, 3.6, 8]} />
          <meshStandardMaterial color="#64748b" metalness={0.75} roughness={0.3} />
        </mesh>
        <mesh position={[0, 3.2, -3.5]}>
          <boxGeometry args={[2.4, 1.1, 0.14]} />
          <meshStandardMaterial color="#2e8b57" emissive="#1e5f3b" emissiveIntensity={0.68} />
        </mesh>
      </group>

      {/* Security Gatehouse */}
      <group
        position={[fp.x - 18, 0, fp.y + fp.heightM + 5.2]}
        {...hoverProps({
          label: 'Security Checkpoint Alpha',
          category: 'Campus Access Control',
          detail: 'Primary truck & visitor badge control',
          status: 'Emergency Override Open'
        })}
      >
        <mesh position={[0, 1.6, 0]} castShadow receiveShadow>
          <boxGeometry args={[3.4, 3.2, 3.2]} />
          <meshStandardMaterial color="#1e232d" roughness={0.65} metalness={0.3} />
        </mesh>
        <mesh position={[3.2, 1.3, 0]}>
          <boxGeometry args={[6.2, 0.16, 0.16]} />
          <meshStandardMaterial color="#f59e0b" roughness={0.4} />
        </mesh>
      </group>

      {/* Grass Berms & Perimeter Security Fence */}
      <mesh position={[cx, -0.22, fp.y - 6.5]} receiveShadow>
        <boxGeometry args={[fp.widthM + 36, 0.08, 7.0]} />
        <meshStandardMaterial color="#18291f" roughness={0.95} />
      </mesh>
      {[
        { pos: [cx, 1.0, fp.y - 20] as const, size: [fp.widthM + 68, 2.0, 0.18] as const },
        { pos: [fp.x - 32, 1.0, cz + 2] as const, size: [0.18, 2.0, fp.heightM + 52] as const },
        {
          pos: [fp.x + fp.widthM + 34, 1.0, cz + 2] as const,
          size: [0.18, 2.0, fp.heightM + 52] as const
        }
      ].map((seg, i) => (
        <mesh key={`fence-${i}`} position={[seg.pos[0], seg.pos[1], seg.pos[2]]}>
          <boxGeometry args={[seg.size[0], seg.size[1], seg.size[2]]} />
          <meshStandardMaterial
            color="#2b313c"
            roughness={0.5}
            metalness={0.65}
            transparent
            opacity={0.55}
          />
        </mesh>
      ))}

      {/* Street Lighting Poles */}
      {streetLights.map(([lx, lz], i) => (
        <group key={`lamp-${i}`} position={[lx, 0, lz]}>
          <mesh position={[0, 4.2, 0]} castShadow>
            <cylinderGeometry args={[0.11, 0.16, 8.4, 8]} />
            <meshStandardMaterial color="#3f4754" metalness={0.8} roughness={0.3} />
          </mesh>
          <mesh position={[0, 8.2, -0.7]}>
            <boxGeometry args={[0.48, 0.18, 1.5]} />
            <meshStandardMaterial
              color="#fed7aa"
              emissive="#fb923c"
              emissiveIntensity={1.6}
              toneMapped={false}
            />
          </mesh>
        </group>
      ))}

      {/* Landscaping Trees */}
      {treeCoords.map(([tx, tz], idx) => (
        <group key={`tree-${idx}`} position={[tx, -0.2, tz]}>
          <mesh position={[0, 1.4, 0]} castShadow>
            <cylinderGeometry args={[0.22, 0.3, 2.8, 7]} />
            <meshStandardMaterial color="#3b2f26" roughness={0.92} />
          </mesh>
          <mesh position={[0, 3.6, 0]} castShadow>
            <coneGeometry args={[1.8, 3.8, 7]} />
            <meshStandardMaterial color="#1f3a2c" roughness={0.86} />
          </mesh>
        </group>
      ))}
    </group>
  );
});
