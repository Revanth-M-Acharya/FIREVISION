import { memo, useEffect, useMemo } from 'react';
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
 * Full-scale industrial campus around ASTRAFORGE AMC-01 (96m x 56m footprint):
 * multi-lane roads, employee parking lot, truck bays, loading docks, hydrants,
 * cooling/substation pad, pipe racks, assembly point, signage, drainage & trees.
 */
export const FacilityEnvironment = memo(function FacilityEnvironment({
  building
}: FacilityEnvironmentProps) {
  const setHoveredObject = useUiStore((s) => s.setHoveredObject);
  const groundFloor = building.floors[0];
  const fp = groundFloor?.footprint ?? { x: 0, y: 0, widthM: 96, heightM: 56 };
  const cx = fp.x + fp.widthM / 2;
  const cz = fp.y + fp.heightM / 2;

  const asphaltTex = useMemo(() => createAsphaltTexture(), []);
  const concreteBump = useMemo(() => createConcreteMicroBumpTexture(), []);

  useEffect(() => {
    return () => {
      asphaltTex.dispose();
      concreteBump.dispose();
    };
  }, [asphaltTex, concreteBump]);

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

  const parkingStalls = useMemo(() => [-22, -17.5, -13, -8.5, -4, 0.5, 5, 9.5, 14, 18.5, 23], []);

  const treeCoords = useMemo(
    () =>
      [
        [fp.x - 16, fp.y - 8],
        [fp.x - 16, fp.y + 14],
        [fp.x - 16, fp.y + 38],
        [fp.x - 16, fp.y + 52],
        [fp.x + fp.widthM + 18, fp.y - 6],
        [fp.x + fp.widthM + 18, fp.y + 22],
        [fp.x + fp.widthM + 18, fp.y + 48],
        [fp.x + 12, fp.y - 10],
        [fp.x + 36, fp.y - 10],
        [fp.x + 60, fp.y - 10],
        [fp.x + 84, fp.y - 10]
      ] as const,
    [fp.widthM, fp.x, fp.y]
  );

  const streetLights = useMemo(
    () =>
      [
        [fp.x - 4, fp.y + fp.heightM + 14.5],
        [fp.x + fp.widthM * 0.25, fp.y + fp.heightM + 14.5],
        [fp.x + fp.widthM * 0.5, fp.y + fp.heightM + 14.5],
        [fp.x + fp.widthM * 0.75, fp.y + fp.heightM + 14.5],
        [fp.x + fp.widthM + 4, fp.y + fp.heightM + 14.5],
        [fp.x - 17, fp.y + 10],
        [fp.x - 17, fp.y + 40]
      ] as const,
    [fp.heightM, fp.widthM, fp.x, fp.y]
  );

  return (
    <group name="facility-environment">
      {/* Ground Campus Terrain Pad (156m x 116m) */}
      <mesh position={[cx, -0.34, cz + 2]} receiveShadow>
        <boxGeometry args={[fp.widthM + 64, 0.2, fp.heightM + 60]} />
        <meshStandardMaterial
          color="#0d0f14"
          bumpMap={concreteBump}
          bumpScale={0.025}
          roughness={0.94}
          metalness={0.04}
        />
      </mesh>

      {/* Building Concrete Sidewalk Apron */}
      <mesh position={[cx, -0.2, cz]} receiveShadow>
        <boxGeometry args={[fp.widthM + 8, 0.12, fp.heightM + 8]} />
        <meshStandardMaterial
          color="#242934"
          bumpMap={concreteBump}
          bumpScale={0.02}
          roughness={0.85}
          metalness={0.08}
        />
      </mesh>

      {/* Perimeter Asphalt Roads (South 2-Lane Arterial + East Truck Service Loop) */}
      <mesh position={[cx, -0.22, fp.y + fp.heightM + 10.5]} receiveShadow>
        <boxGeometry args={[fp.widthM + 52, 0.08, 12]} />
        <meshStandardMaterial map={asphaltTex} roughness={0.92} metalness={0.06} />
      </mesh>
      <mesh position={[fp.x + fp.widthM + 11, -0.22, cz + 4]} receiveShadow>
        <boxGeometry args={[10, 0.08, fp.heightM + 26]} />
        <meshStandardMaterial map={asphaltTex} roughness={0.92} metalness={0.06} />
      </mesh>

      {/* Road Dashed Centerline */}
      {Array.from({ length: 22 }).map((_, idx) => (
        <mesh
          key={`lane-${idx}`}
          position={[fp.x - 18 + idx * 6.2, -0.17, fp.y + fp.heightM + 10.5]}
        >
          <boxGeometry args={[2.8, 0.015, 0.2]} />
          <meshStandardMaterial color="#d97706" roughness={0.6} />
        </mesh>
      ))}

      {/* Fire Engine Staging Bay + EMS Ambulance Bay */}
      <mesh position={[fp.x + 16, -0.175, fp.y + fp.heightM + 6.5]} receiveShadow>
        <boxGeometry args={[13, 0.04, 5.2]} />
        <meshStandardMaterial color="#3b1212" roughness={0.78} />
      </mesh>
      <mesh position={[fp.x + fp.widthM - 16, -0.175, fp.y + fp.heightM + 6.5]} receiveShadow>
        <boxGeometry args={[12, 0.04, 5.2]} />
        <meshStandardMaterial color="#12281c" roughness={0.78} />
      </mesh>

      {/* Raised Concrete Road Curbs & Jersey Barriers */}
      <mesh position={[cx, -0.12, fp.y + fp.heightM + 4.2]} receiveShadow>
        <boxGeometry args={[fp.widthM + 46, 0.14, 0.4]} />
        <meshStandardMaterial color="#3a414e" roughness={0.85} />
      </mesh>
      {[-36, -24, 24, 36].map((dx, i) => (
        <mesh
          key={`jersey-${i}`}
          position={[cx + dx, 0.25, fp.y + fp.heightM + 3.9]}
          castShadow
          receiveShadow
        >
          <boxGeometry args={[4.5, 0.72, 0.55]} />
          <meshStandardMaterial color="#4b5563" roughness={0.85} />
        </mesh>
      ))}

      {/* Pedestrian Crosswalks & Storm Drainage Grates */}
      {[-3.2, -1.6, 0, 1.6, 3.2].map((off, idx) => (
        <mesh key={`xwalk-${idx}`} position={[cx + off, -0.17, fp.y + fp.heightM + 7.2]}>
          <boxGeometry args={[0.8, 0.015, 3.6]} />
          <meshStandardMaterial color="#e5e7eb" roughness={0.7} />
        </mesh>
      ))}
      {[fp.x + 12, fp.x + 48, fp.x + 84].map((dx, idx) => (
        <mesh key={`drain-${idx}`} position={[dx, -0.17, fp.y + fp.heightM + 4.8]}>
          <boxGeometry args={[1.8, 0.02, 0.8]} />
          <meshStandardMaterial color="#1f2937" roughness={0.5} metalness={0.85} />
        </mesh>
      ))}

      {/* West Parking Lot */}
      <mesh position={[fp.x - 10, -0.22, cz]} receiveShadow>
        <boxGeometry args={[11, 0.06, fp.heightM - 2]} />
        <meshStandardMaterial color="#171b22" roughness={0.9} />
      </mesh>
      {parkingStalls.map((offset, idx) => (
        <mesh key={`stall-${idx}`} position={[fp.x - 10, -0.18, cz + offset]}>
          <boxGeometry args={[7.5, 0.01, 0.14]} />
          <meshStandardMaterial color="#475569" roughness={0.7} />
        </mesh>
      ))}

      {/* East Freight Loading Dock & Overhead Pipe Rack */}
      <mesh
        position={[fp.x + fp.widthM + 4.5, 0.2, fp.y + 14]}
        castShadow
        receiveShadow
        {...hoverProps({
          label: 'East Freight Loading Dock',
          category: 'Logistics',
          detail: 'Receiving & Shipping Apron'
        })}
      >
        <boxGeometry args={[6.5, 0.72, 14]} />
        <meshStandardMaterial color="#2b313e" roughness={0.82} metalness={0.22} />
      </mesh>

      <group
        position={[fp.x + fp.widthM - 2, 0, fp.y + 42]}
        {...hoverProps({
          label: 'Industrial Pipe Rack',
          category: 'Plant Utility',
          detail: 'Process Steam & Chilled Water Header'
        })}
      >
        <mesh position={[4.5, 3.8, 0]} castShadow>
          <boxGeometry args={[9.5, 0.45, 2.2]} />
          <meshStandardMaterial color="#475569" metalness={0.72} roughness={0.35} />
        </mesh>
        <mesh position={[8.6, 1.9, -0.8]} castShadow>
          <cylinderGeometry args={[0.16, 0.16, 4.0, 8]} />
          <meshStandardMaterial color="#334155" metalness={0.7} roughness={0.4} />
        </mesh>
        <mesh position={[8.6, 1.9, 0.8]} castShadow>
          <cylinderGeometry args={[0.16, 0.16, 4.0, 8]} />
          <meshStandardMaterial color="#334155" metalness={0.7} roughness={0.4} />
        </mesh>
      </group>

      {/* Main High-Voltage Transformer & Cooling Units (North-East Yard) */}
      <group
        position={[fp.x + fp.widthM + 10, 0, fp.y + 8]}
        {...hoverProps({
          label: '13.8kV Main Transformer Substation',
          category: 'Power Distribution',
          detail: 'Feed to AMC-01 Switchgear Vault'
        })}
      >
        <mesh position={[0, 1.1, 0]} castShadow receiveShadow>
          <boxGeometry args={[4.4, 2.2, 3.4]} />
          <meshStandardMaterial color="#374151" roughness={0.5} metalness={0.55} />
        </mesh>
        <mesh position={[-4.5, 1.3, 0]} castShadow>
          <cylinderGeometry args={[1.1, 1.1, 2.6, 12]} />
          <meshStandardMaterial color="#475569" roughness={0.45} metalness={0.65} />
        </mesh>
      </group>

      {/* 4 Campus Fire Hydrants */}
      {(
        [
          [fp.x + 26, fp.y + fp.heightM + 3.2],
          [fp.x + 70, fp.y + fp.heightM + 3.2],
          [fp.x + 26, fp.y - 3.2],
          [fp.x + 70, fp.y - 3.2]
        ] as const
      ).map(([hx, hz], idx) => (
        <group
          key={`hydrant-${idx}`}
          position={[hx, -0.14, hz]}
          {...hoverProps({
            label: `Campus Fire Hydrant FH-0${idx + 1}`,
            category: 'Suppression Water',
            detail: 'Pressurized Loop 7.5 bar'
          })}
        >
          <mesh position={[0, 0.48, 0]} castShadow>
            <cylinderGeometry args={[0.18, 0.21, 0.96, 10]} />
            <meshStandardMaterial color="#b91c1c" roughness={0.35} metalness={0.4} />
          </mesh>
          <mesh position={[0, 0.72, 0]} rotation={[0, 0, Math.PI * 0.5]}>
            <cylinderGeometry args={[0.1, 0.1, 0.52, 8]} />
            <meshStandardMaterial color="#d1d5db" roughness={0.3} metalness={0.8} />
          </mesh>
        </group>
      ))}

      {/* Emergency Assembly / Muster Point */}
      <group
        position={[fp.x + fp.widthM + 10, -0.16, fp.y - 7]}
        {...hoverProps({
          label: 'Emergency Assembly Point (Muster Zone A)',
          category: 'Evacuation',
          detail: 'Primary Headcount Staging Area'
        })}
      >
        <mesh receiveShadow>
          <boxGeometry args={[9.0, 0.08, 7.0]} />
          <meshStandardMaterial color="#142d20" roughness={0.82} />
        </mesh>
        <mesh position={[0, 1.6, -2.8]}>
          <cylinderGeometry args={[0.09, 0.09, 3.2, 8]} />
          <meshStandardMaterial color="#64748b" metalness={0.75} roughness={0.3} />
        </mesh>
        <mesh position={[0, 2.9, -2.8]}>
          <boxGeometry args={[2.0, 0.9, 0.12]} />
          <meshStandardMaterial color="#2e8b57" emissive="#1e5f3b" emissiveIntensity={0.68} />
        </mesh>
      </group>

      {/* Security Gatehouse & Directional Signs */}
      <group
        position={[fp.x - 13, 0, fp.y + fp.heightM + 4.2]}
        {...hoverProps({
          label: 'Security Gatehouse & Checkpoint',
          category: 'Site Access',
          detail: 'AMC-01 Main Gate'
        })}
      >
        <mesh position={[0, 1.5, 0]} castShadow receiveShadow>
          <boxGeometry args={[2.8, 3.0, 2.8]} />
          <meshStandardMaterial color="#1e232d" roughness={0.65} metalness={0.3} />
        </mesh>
        <mesh position={[2.8, 1.2, 0]}>
          <boxGeometry args={[5.2, 0.14, 0.14]} />
          <meshStandardMaterial color="#f59e0b" roughness={0.4} />
        </mesh>
      </group>

      {/* Campus Perimeter Security Fence & Grass Verge */}
      <mesh position={[cx, -0.22, fp.y - 6]} receiveShadow>
        <boxGeometry args={[fp.widthM + 26, 0.08, 6.5]} />
        <meshStandardMaterial color="#18291f" roughness={0.95} />
      </mesh>
      {[
        { pos: [cx, 0.9, fp.y - 13] as const, size: [fp.widthM + 44, 1.8, 0.16] as const },
        { pos: [fp.x - 20, 0.9, cz + 2] as const, size: [0.16, 1.8, fp.heightM + 36] as const },
        {
          pos: [fp.x + fp.widthM + 22, 0.9, cz + 2] as const,
          size: [0.16, 1.8, fp.heightM + 36] as const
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
          <mesh position={[0, 3.6, 0]} castShadow>
            <cylinderGeometry args={[0.1, 0.14, 7.2, 8]} />
            <meshStandardMaterial color="#3f4754" metalness={0.8} roughness={0.3} />
          </mesh>
          <mesh position={[0, 7.1, -0.6]}>
            <boxGeometry args={[0.42, 0.16, 1.3]} />
            <meshStandardMaterial
              color="#fed7aa"
              emissive="#fb923c"
              emissiveIntensity={1.6}
              toneMapped={false}
            />
          </mesh>
        </group>
      ))}

      {/* Perimeter Landscaping Trees & Shrubs */}
      {treeCoords.map(([tx, tz], idx) => (
        <group key={`tree-${idx}`} position={[tx, -0.2, tz]}>
          <mesh position={[0, 1.3, 0]} castShadow>
            <cylinderGeometry args={[0.2, 0.28, 2.6, 7]} />
            <meshStandardMaterial color="#3b2f26" roughness={0.92} />
          </mesh>
          <mesh position={[0, 3.3, 0]} castShadow>
            <coneGeometry args={[1.6, 3.4, 7]} />
            <meshStandardMaterial color="#1f3a2c" roughness={0.86} />
          </mesh>
        </group>
      ))}
    </group>
  );
});
