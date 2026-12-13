import { memo, useEffect, useMemo, useRef } from 'react';
import * as THREE from 'three';
import { useUiStore } from '../../state/useUiStore';
import type { OccupantState } from '../../types/snapshot';
import { victimBucketColor } from '../../utils/colorScale';

interface ProceduralOccupantsProps {
  readonly occupants: readonly OccupantState[];
  readonly selectedFloorId: number;
  readonly floorIsolationOnly: boolean;
}

export const ProceduralOccupants = memo(function ProceduralOccupants({
  occupants,
  selectedFloorId,
  floorIsolationOnly
}: ProceduralOccupantsProps) {
  const meshRef = useRef<THREE.InstancedMesh>(null);
  const setHoveredObject = useUiStore((s) => s.setHoveredObject);
  const visible = useMemo(
    () => (floorIsolationOnly ? occupants.filter((o) => o.floorId === selectedFloorId) : occupants),
    [occupants, floorIsolationOnly, selectedFloorId]
  );

  const geometry = useMemo(() => new THREE.CapsuleGeometry(0.28, 0.85, 4, 8), []);
  const material = useMemo(
    () =>
      new THREE.MeshStandardMaterial({
        roughness: 0.45,
        metalness: 0.1
      }),
    []
  );

  useEffect(() => {
    return () => {
      geometry.dispose();
      material.dispose();
    };
  }, [geometry, material]);

  useEffect(() => {
    const inst = meshRef.current;
    if (!inst) {
      return;
    }
    const dummy = new THREE.Object3D();
    const color = new THREE.Color();
    visible.forEach((occ, idx) => {
      dummy.position.set(occ.position.x, occ.position.y + 0.72, occ.position.z);
      dummy.rotation.set(0, 0, 0);
      dummy.scale.setScalar(occ.trapped ? 1.15 : 1.0);
      dummy.updateMatrix();
      inst.setMatrixAt(idx, dummy.matrix);
      color.set(victimBucketColor(occ.bucket));
      inst.setColorAt(idx, color);
    });
    inst.instanceMatrix.needsUpdate = true;
    if (inst.instanceColor) {
      inst.instanceColor.needsUpdate = true;
    }
  }, [visible]);

  if (visible.length === 0) {
    return null;
  }

  return (
    <group name="procedural-occupants">
      <instancedMesh
        ref={meshRef}
        args={[geometry, material, visible.length]}
        onPointerOver={(e) => {
          e.stopPropagation();
          const occ = e.instanceId !== undefined ? visible[e.instanceId] : undefined;
          if (occ) {
            setHoveredObject({
              label: `Victim ${occ.label}`,
              category: `Occupant • ${occ.bucket}`,
              detail: `Priority ${occ.priorityScore.toFixed(1)} • Survivability ${Math.round(occ.survivability * 100)}%`
            });
          }
        }}
        onPointerOut={(e) => {
          e.stopPropagation();
          setHoveredObject(null);
        }}
      />
      {visible
        .filter((o) => o.trapped)
        .map((o) => (
          <mesh
            key={`trap-${o.id}`}
            position={[o.position.x, o.position.y + 0.12, o.position.z]}
            rotation={[-Math.PI / 2, 0, 0]}
          >
            <ringGeometry args={[0.45, 0.68, 24]} />
            <meshBasicMaterial color="#E53935" side={THREE.DoubleSide} />
          </mesh>
        ))}
    </group>
  );
});
