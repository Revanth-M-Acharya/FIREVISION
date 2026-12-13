import { memo, useEffect, useMemo } from 'react';
import * as THREE from 'three';
import {
  createAsphaltTexture,
  createConcreteMicroBumpTexture
} from '../../assets/proceduralTextures';
import type { BuildingModel } from '../../types/snapshot';

interface FacilityEnvironmentProps {
  readonly building: BuildingModel;
}

const TREE_OFFSETS = [
  [-8, -7],
  [-8, 12],
  [-8, 32],
  [56, -7],
  [56, 12],
  [56, 32],
  [6, -9],
  [24, -9],
  [42, -9]
] as const;

/**
 * Grounded realistic campus environment around the building: concrete apron,
 * perimeter sidewalks, two-lane asphalt road, dedicated fire/ambulance bays,
 * parking stalls, perimeter fence, security gate, street lights, and landscaping.
 */
export const FacilityEnvironment = memo(function FacilityEnvironment({
  building
}: FacilityEnvironmentProps) {
  const groundFloor = building.floors[0];
  const fp = groundFloor?.footprint ?? { x: 0, y: 0, widthM: 48, heightM: 32 };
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

  const parkingStalls = useMemo(() => [-14, -10.5, -7, -3.5, 0, 3.5, 7, 10.5, 14], []);

  const fenceSegments = useMemo(
    () => [
      { pos: [cx, 0.75, fp.y - 11] as const, size: [fp.widthM + 26, 1.5, 0.14] as const },
      { pos: [fp.x - 13, 0.75, cz + 2] as const, size: [0.14, 1.5, fp.heightM + 26] as const },
      {
        pos: [fp.x + fp.widthM + 13, 0.75, cz + 2] as const,
        size: [0.14, 1.5, fp.heightM + 26] as const
      }
    ],
    [cx, cz, fp.heightM, fp.widthM, fp.x, fp.y]
  );

  const streetLights = useMemo(
    () =>
      [
        [fp.x - 2, fp.y + fp.heightM + 12.2],
        [fp.x + fp.widthM * 0.35, fp.y + fp.heightM + 12.2],
        [fp.x + fp.widthM * 0.7, fp.y + fp.heightM + 12.2],
        [fp.x + fp.widthM + 2, fp.y + fp.heightM + 12.2]
      ] as const,
    [fp.heightM, fp.widthM, fp.x, fp.y]
  );

  return (
    <group name="facility-environment">
      {/* Ground Campus Grade Pad */}
      <mesh position={[cx, -0.32, cz + 3]} receiveShadow>
        <boxGeometry args={[fp.widthM + 44, 0.2, fp.heightM + 46]} />
        <meshStandardMaterial
          color="#0e1015"
          bumpMap={concreteBump}
          bumpScale={0.025}
          roughness={0.94}
          metalness={0.04}
        />
      </mesh>

      {/* Building Sidewalk Apron / Perimeter Walkway */}
      <mesh position={[cx, -0.18, cz]} receiveShadow>
        <boxGeometry args={[fp.widthM + 6.5, 0.12, fp.heightM + 6.5]} />
        <meshStandardMaterial
          color="#232832"
          bumpMap={concreteBump}
          bumpScale={0.02}
          roughness={0.86}
          metalness={0.08}
        />
      </mesh>

      {/* Emergency Staging Roadway (Asphalt 2-lane south frontage) */}
      <mesh position={[cx, -0.2, fp.y + fp.heightM + 8.5]} receiveShadow>
        <boxGeometry args={[fp.widthM + 36, 0.08, 10]} />
        <meshStandardMaterial map={asphaltTex} roughness={0.92} metalness={0.06} />
      </mesh>

      {/* Road Dashed Centerline */}
      {Array.from({ length: 14 }).map((_, idx) => (
        <mesh
          key={`lane-${idx}`}
          position={[fp.x - 10 + idx * 5.2, -0.155, fp.y + fp.heightM + 8.5]}
          receiveShadow
        >
          <boxGeometry args={[2.4, 0.015, 0.18]} />
          <meshStandardMaterial color="#d97706" roughness={0.6} />
        </mesh>
      ))}

      {/* Dedicated Fire Truck Staging Apron */}
      <mesh position={[fp.x + 8, -0.16, fp.y + fp.heightM + 5.2]} receiveShadow>
        <boxGeometry args={[9.5, 0.04, 4.4]} />
        <meshStandardMaterial color="#3b1212" roughness={0.78} />
      </mesh>
      <mesh position={[fp.x + 8, -0.138, fp.y + fp.heightM + 3.05]}>
        <boxGeometry args={[9.5, 0.01, 0.14]} />
        <meshStandardMaterial color="#dc2626" emissive="#7f1d1d" emissiveIntensity={0.45} />
      </mesh>

      {/* Dedicated EMS Ambulance Bay */}
      <mesh position={[fp.x + fp.widthM - 9, -0.16, fp.y + fp.heightM + 5.2]} receiveShadow>
        <boxGeometry args={[8.5, 0.04, 4.4]} />
        <meshStandardMaterial color="#12281c" roughness={0.78} />
      </mesh>
      <mesh position={[fp.x + fp.widthM - 9, -0.138, fp.y + fp.heightM + 3.05]}>
        <boxGeometry args={[8.5, 0.01, 0.14]} />
        <meshStandardMaterial color="#2e8b57" emissive="#1e5f3b" emissiveIntensity={0.4} />
      </mesh>

      {/* Parking Bay Zone (West Apron) */}
      <mesh position={[fp.x - 8, -0.2, cz - 1]} receiveShadow>
        <boxGeometry args={[7.5, 0.06, fp.heightM - 2]} />
        <meshStandardMaterial color="#171b22" roughness={0.9} />
      </mesh>
      {parkingStalls.map((offset, idx) => (
        <mesh key={`stall-${idx}`} position={[fp.x - 8, -0.165, cz + offset]} receiveShadow>
          <boxGeometry args={[5.5, 0.01, 0.12]} />
          <meshStandardMaterial color="#475569" roughness={0.7} />
        </mesh>
      ))}

      {/* Loading Dock Ramp (East Side) */}
      <mesh position={[fp.x + fp.widthM + 3.6, 0.15, fp.y + 8]} receiveShadow>
        <boxGeometry args={[5.2, 0.55, 7.2]} />
        <meshStandardMaterial color="#29303b" roughness={0.82} metalness={0.18} />
      </mesh>

      {/* Security Entrance Gatehouse & Barrier Arm */}
      <group position={[fp.x - 10, 0, fp.y + fp.heightM + 3.2]}>
        <mesh position={[0, 1.35, 0]} castShadow receiveShadow>
          <boxGeometry args={[2.2, 2.7, 2.4]} />
          <meshStandardMaterial color="#1e232d" roughness={0.65} metalness={0.3} />
        </mesh>
        <mesh position={[2.2, 1.1, 0]}>
          <boxGeometry args={[4.2, 0.12, 0.12]} />
          <meshStandardMaterial color="#f59e0b" roughness={0.4} />
        </mesh>
      </group>

      {/* Raised Road Curbs & Pedestrian Crosswalk */}
      <mesh position={[cx, -0.11, fp.y + fp.heightM + 3.4]} receiveShadow>
        <boxGeometry args={[fp.widthM + 34, 0.14, 0.35]} />
        <meshStandardMaterial color="#3a414e" roughness={0.85} />
      </mesh>
      {[-2, -0.8, 0.4, 1.6, 2.8].map((off, idx) => (
        <mesh key={`xwalk-${idx}`} position={[cx + off, -0.155, fp.y + fp.heightM + 5.8]}>
          <boxGeometry args={[0.6, 0.015, 2.8]} />
          <meshStandardMaterial color="#e5e7eb" roughness={0.7} />
        </mesh>
      ))}

      {/* Fire Hydrants at Curb Corners */}
      {(
        [
          [fp.x + 15.5, fp.y + fp.heightM + 2.8],
          [fp.x + fp.widthM - 3.0, fp.y + fp.heightM + 2.8]
        ] as const
      ).map(([hx, hz], idx) => (
        <group key={`hydrant-${idx}`} position={[hx, -0.14, hz]}>
          <mesh position={[0, 0.45, 0]} castShadow>
            <cylinderGeometry args={[0.16, 0.19, 0.9, 10]} />
            <meshStandardMaterial color="#b91c1c" roughness={0.35} metalness={0.4} />
          </mesh>
          <mesh position={[0, 0.68, 0]} rotation={[0, 0, Math.PI * 0.5]}>
            <cylinderGeometry args={[0.09, 0.09, 0.48, 8]} />
            <meshStandardMaterial color="#d1d5db" roughness={0.3} metalness={0.8} />
          </mesh>
        </group>
      ))}

      {/* Emergency Assembly / Muster Point Pad (North-East Apron) */}
      <group position={[fp.x + fp.widthM + 6.8, -0.14, fp.y + 2]}>
        <mesh receiveShadow>
          <boxGeometry args={[6.4, 0.08, 6.4]} />
          <meshStandardMaterial color="#142d20" roughness={0.82} />
        </mesh>
        <mesh position={[0, 1.4, -2.5]}>
          <cylinderGeometry args={[0.08, 0.08, 2.8, 8]} />
          <meshStandardMaterial color="#64748b" metalness={0.75} roughness={0.3} />
        </mesh>
        <mesh position={[0, 2.5, -2.5]}>
          <boxGeometry args={[1.4, 0.75, 0.1]} />
          <meshStandardMaterial color="#2e8b57" emissive="#1e5f3b" emissiveIntensity={0.65} />
        </mesh>
      </group>

      {/* Utility Poles, Ground Transformer Pad, Drainage Grates & Safety Bollards */}
      <group position={[fp.x + fp.widthM + 9.2, 0, fp.y + fp.heightM + 10]}>
        <mesh position={[0, 3.6, 0]} castShadow>
          <cylinderGeometry args={[0.14, 0.18, 7.2, 8]} />
          <meshStandardMaterial color="#4b3f35" roughness={0.9} />
        </mesh>
        <mesh position={[0, 6.7, 0]}>
          <boxGeometry args={[2.2, 0.14, 0.14]} />
          <meshStandardMaterial color="#52525b" roughness={0.6} />
        </mesh>
        <mesh position={[-2.2, 0.65, -2.5]} castShadow receiveShadow>
          <boxGeometry args={[1.9, 1.3, 1.5]} />
          <meshStandardMaterial color="#374151" roughness={0.55} metalness={0.45} />
        </mesh>
      </group>

      {/* Grass Verge Strips Framing Outer Campus Sidewalk */}
      <mesh position={[cx, -0.21, fp.y - 4.2]} receiveShadow>
        <boxGeometry args={[fp.widthM + 12, 0.08, 3.6]} />
        <meshStandardMaterial color="#18291f" roughness={0.95} />
      </mesh>

      {/* Storm Drainage Grates along Curb Line */}
      {[fp.x + 12, fp.x + fp.widthM * 0.5, fp.x + fp.widthM - 12].map((dx, idx) => (
        <mesh key={`drain-${idx}`} position={[dx, -0.155, fp.y + fp.heightM + 4.1]}>
          <boxGeometry args={[1.4, 0.02, 0.65]} />
          <meshStandardMaterial color="#1f2937" roughness={0.5} metalness={0.85} />
        </mesh>
      ))}

      {/* Entrance Security Bollards */}
      {[-3.4, -1.8, 1.8, 3.4].map((off, idx) => (
        <mesh
          key={`bollard-${idx}`}
          position={[cx + off, 0.35, fp.y + fp.heightM + 2.6]}
          castShadow
        >
          <cylinderGeometry args={[0.1, 0.11, 0.85, 8]} />
          <meshStandardMaterial color="#f59e0b" roughness={0.35} metalness={0.55} />
        </mesh>
      ))}

      {/* Perimeter Security Fence & Landscape Bushes */}
      {fenceSegments.map((seg, i) => (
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

      {/* Street Lights along Front Emergency Access Road */}
      {streetLights.map(([lx, lz], i) => (
        <group key={`lamp-${i}`} position={[lx, 0, lz]}>
          <mesh position={[0, 3.2, 0]} castShadow>
            <cylinderGeometry args={[0.09, 0.13, 6.4, 8]} />
            <meshStandardMaterial color="#3f4754" metalness={0.8} roughness={0.3} />
          </mesh>
          <mesh position={[0, 6.35, -0.55]}>
            <boxGeometry args={[0.35, 0.14, 1.2]} />
            <meshStandardMaterial
              color="#fed7aa"
              emissive="#fb923c"
              emissiveIntensity={1.6}
              toneMapped={false}
            />
          </mesh>
        </group>
      ))}

      {/* Lightweight Low-Poly Trees & Shrubs */}
      {TREE_OFFSETS.map(([dx, dz], idx) => (
        <group key={`tree-${idx}`} position={[fp.x + dx, -0.18, fp.y + dz]}>
          <mesh position={[0, 1.1, 0]} castShadow>
            <cylinderGeometry args={[0.16, 0.24, 2.2, 7]} />
            <meshStandardMaterial color="#3b2f26" roughness={0.92} />
          </mesh>
          <mesh position={[0, 2.9, 0]} castShadow>
            <coneGeometry args={[1.35, 3.0, 7]} />
            <meshStandardMaterial color="#1f3a2c" roughness={0.86} />
          </mesh>
          <mesh position={[1.15, 0.45, 0.4]} castShadow>
            <dodecahedronGeometry args={[0.55, 0]} />
            <meshStandardMaterial color="#254233" roughness={0.9} />
          </mesh>
        </group>
      ))}
    </group>
  );
});

void THREE;
