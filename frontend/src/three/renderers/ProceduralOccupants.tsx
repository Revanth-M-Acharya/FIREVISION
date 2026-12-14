import { memo, useMemo, useRef } from 'react';
import { useFrame } from '@react-three/fiber';
import * as THREE from 'three';
import { useUiStore } from '../../state/useUiStore';
import type { OccupantState } from '../../types/snapshot';
import { victimBucketColor } from '../../utils/colorScale';

interface ProceduralOccupantsProps {
  readonly occupants: readonly OccupantState[];
  readonly selectedFloorId: number;
  readonly floorIsolationOnly: boolean;
}

function AnimatedOccupant({ occ }: { readonly occ: OccupantState }) {
  const groupRef = useRef<THREE.Group>(null);
  const leftArmRef = useRef<THREE.Mesh>(null);
  const rightArmRef = useRef<THREE.Mesh>(null);
  const setHoveredObject = useUiStore((s) => s.setHoveredObject);
  const color = victimBucketColor(occ.bucket);
  const isPanic = occ.trapped || occ.bucket === 'Critical';
  const targetVec = useMemo(
    () => new THREE.Vector3(occ.position.x, occ.position.y, occ.position.z),
    [occ.position.x, occ.position.y, occ.position.z]
  );

  useFrame(({ clock }, delta) => {
    const grp = groupRef.current;
    if (!grp) return;
    const dist = grp.position.distanceTo(targetVec);
    grp.position.lerp(targetVec, 1 - Math.exp(-Math.min(delta, 0.1) * 7.5));
    const t = clock.elapsedTime + occ.id * 1.3;

    if (isPanic) {
      // Help-requested / panic waving animation
      if (leftArmRef.current) leftArmRef.current.rotation.z = 2.4 + Math.sin(t * 9.0) * 0.45;
      if (rightArmRef.current) rightArmRef.current.rotation.z = -2.4 - Math.sin(t * 9.0) * 0.45;
    } else if (dist > 0.05) {
      // Walking / running stride
      grp.position.y = occ.position.y + Math.abs(Math.sin(t * 8.0)) * 0.05;
      if (leftArmRef.current) leftArmRef.current.rotation.x = Math.sin(t * 8.0) * 0.5;
      if (rightArmRef.current) rightArmRef.current.rotation.x = -Math.sin(t * 8.0) * 0.5;
    } else {
      // Waiting / poor-visibility cautious idle
      if (leftArmRef.current) leftArmRef.current.rotation.z = 0.2;
      if (rightArmRef.current) rightArmRef.current.rotation.z = -0.2;
    }
  });

  return (
    <group
      ref={groupRef}
      position={[occ.position.x, occ.position.y, occ.position.z]}
      onPointerOver={(e) => {
        e.stopPropagation();
        setHoveredObject({
          label: `Victim ${occ.label}`,
          category: `Occupant • ${occ.bucket}`,
          detail: `Priority ${occ.priorityScore.toFixed(1)} • Survivability ${Math.round(occ.survivability * 100)}%`,
          status: occ.trapped ? 'Trapped — Help Requested' : 'Evacuating'
        });
      }}
      onPointerOut={(e) => {
        e.stopPropagation();
        setHoveredObject(null);
      }}
    >
      {/* Torso */}
      <mesh position={[0, 0.72, 0]} castShadow>
        <capsuleGeometry args={[0.24, 0.65, 4, 8]} />
        <meshStandardMaterial color={color} roughness={0.42} metalness={0.1} />
      </mesh>
      {/* Head */}
      <mesh position={[0, 1.32, 0]} castShadow>
        <sphereGeometry args={[0.17, 10, 10]} />
        <meshStandardMaterial color="#f1f5f9" roughness={0.35} />
      </mesh>
      {/* Left & Right Arms for panic/running/waiting motion */}
      <mesh ref={leftArmRef} position={[-0.3, 0.92, 0]}>
        <capsuleGeometry args={[0.07, 0.42, 4, 6]} />
        <meshStandardMaterial color={color} roughness={0.45} />
      </mesh>
      <mesh ref={rightArmRef} position={[0.3, 0.92, 0]}>
        <capsuleGeometry args={[0.07, 0.42, 4, 6]} />
        <meshStandardMaterial color={color} roughness={0.45} />
      </mesh>
      {occ.trapped && (
        <mesh position={[0, 0.12, 0]} rotation={[-Math.PI / 2, 0, 0]}>
          <ringGeometry args={[0.5, 0.85, 24]} />
          <meshBasicMaterial color="#ef4444" side={THREE.DoubleSide} />
        </mesh>
      )}
    </group>
  );
}

export const ProceduralOccupants = memo(function ProceduralOccupants({
  occupants,
  selectedFloorId,
  floorIsolationOnly
}: ProceduralOccupantsProps) {
  const visible = useMemo(
    () => (floorIsolationOnly ? occupants.filter((o) => o.floorId === selectedFloorId) : occupants),
    [occupants, floorIsolationOnly, selectedFloorId]
  );

  if (visible.length === 0) {
    return null;
  }

  return (
    <group name="procedural-occupants">
      {visible.map((occ) => (
        <AnimatedOccupant key={occ.id} occ={occ} />
      ))}
    </group>
  );
});
