import { memo, useMemo, useRef } from 'react';
import { useFrame } from '@react-three/fiber';
import * as THREE from 'three';
import type { FirefighterState } from '../../types/snapshot';
import { firefighterStateColor } from '../../utils/colorScale';

interface ProceduralFirefightersProps {
  readonly firefighters: readonly FirefighterState[];
  readonly selectedFloorId: number;
  readonly selectedFirefighterId: number | null;
  readonly floorIsolationOnly: boolean;
  readonly onSelectFirefighter: (id: number) => void;
}

function ResponderActor({
  ff,
  selected,
  onSelect
}: {
  readonly ff: FirefighterState;
  readonly selected: boolean;
  readonly onSelect: (id: number) => void;
}) {
  const groupRef = useRef<THREE.Group>(null);
  const targetVec = useMemo(
    () => new THREE.Vector3(ff.position.x, ff.position.y, ff.position.z),
    [ff.position.x, ff.position.y, ff.position.z]
  );

  useFrame((_, delta) => {
    const grp = groupRef.current;
    if (!grp) return;
    grp.position.lerp(targetVec, 1 - Math.exp(-Math.min(delta, 0.1) * 9));
  });

  const badgeColor = firefighterStateColor(ff.state);

  return (
    <group
      ref={groupRef}
      position={[ff.position.x, ff.position.y, ff.position.z]}
      onClick={(e) => {
        e.stopPropagation();
        onSelect(ff.id);
      }}
    >
      <mesh position={[0, 0.78, 0]} castShadow>
        <capsuleGeometry args={[0.3, 0.85, 6, 12]} />
        <meshStandardMaterial color={badgeColor} roughness={0.4} metalness={0.2} />
      </mesh>
      <mesh position={[0, 1.56, 0]} castShadow>
        <sphereGeometry args={[0.24, 12, 12]} />
        <meshStandardMaterial color="#f5f5f5" roughness={0.28} metalness={0.35} />
      </mesh>
      <mesh position={[0, 0.92, -0.32]} castShadow>
        <boxGeometry args={[0.36, 0.56, 0.2]} />
        <meshStandardMaterial color="#F59E0B" roughness={0.38} metalness={0.25} />
      </mesh>
      <mesh position={[0, 0.08, 0]} rotation={[-Math.PI / 2, 0, 0]}>
        <ringGeometry args={[0.45, selected ? 0.85 : 0.65, 24]} />
        <meshBasicMaterial color={selected ? '#FFFFFF' : badgeColor} side={THREE.DoubleSide} />
      </mesh>
    </group>
  );
}

export const ProceduralFirefighters = memo(function ProceduralFirefighters({
  firefighters,
  selectedFloorId,
  selectedFirefighterId,
  floorIsolationOnly,
  onSelectFirefighter
}: ProceduralFirefightersProps) {
  const visible = useMemo(
    () =>
      floorIsolationOnly ? firefighters.filter((f) => f.floorId === selectedFloorId) : firefighters,
    [firefighters, floorIsolationOnly, selectedFloorId]
  );

  return (
    <group name="procedural-firefighters">
      {visible.map((ff) => (
        <ResponderActor
          key={ff.id}
          ff={ff}
          selected={ff.id === selectedFirefighterId}
          onSelect={onSelectFirefighter}
        />
      ))}
    </group>
  );
});
