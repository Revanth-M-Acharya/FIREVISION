import { memo, useMemo } from 'react';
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
      {visible.map((ff) => {
        const badgeColor = firefighterStateColor(ff.state);
        const selected = ff.id === selectedFirefighterId;
        return (
          <group
            key={ff.id}
            position={[ff.position.x, ff.position.y, ff.position.z]}
            onClick={(e) => {
              e.stopPropagation();
              onSelectFirefighter(ff.id);
            }}
          >
            {/* Torso CapsuleGeometry */}
            <mesh position={[0, 0.78, 0]}>
              <capsuleGeometry args={[0.3, 0.85, 6, 12]} />
              <meshStandardMaterial color={badgeColor} roughness={0.4} metalness={0.2} />
            </mesh>
            {/* Helmet SphereGeometry */}
            <mesh position={[0, 1.56, 0]}>
              <sphereGeometry args={[0.24, 12, 12]} />
              <meshStandardMaterial color="#f5f5f5" roughness={0.3} metalness={0.35} />
            </mesh>
            {/* SCBA Pack BoxGeometry */}
            <mesh position={[0, 0.92, -0.32]}>
              <boxGeometry args={[0.36, 0.56, 0.2]} />
              <meshStandardMaterial color="#FFB300" roughness={0.4} />
            </mesh>
            {/* Mission Status Ring Indicator */}
            <mesh position={[0, 0.08, 0]} rotation={[-Math.PI / 2, 0, 0]}>
              <ringGeometry args={[0.45, selected ? 0.85 : 0.65, 24]} />
              <meshBasicMaterial
                color={selected ? '#FFFFFF' : badgeColor}
                side={THREE.DoubleSide}
              />
            </mesh>
          </group>
        );
      })}
    </group>
  );
});
