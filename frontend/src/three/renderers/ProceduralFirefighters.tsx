import { memo, useMemo, useRef } from 'react';
import { useFrame } from '@react-three/fiber';
import * as THREE from 'three';
import { useUiStore } from '../../state/useUiStore';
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
  animated,
  onSelect
}: {
  readonly ff: FirefighterState;
  readonly selected: boolean;
  readonly animated: boolean;
  readonly onSelect: (id: number) => void;
}) {
  const groupRef = useRef<THREE.Group>(null);
  const beaconRef = useRef<THREE.MeshBasicMaterial>(null);
  const setHoveredObject = useUiStore((s) => s.setHoveredObject);
  const targetVec = useMemo(
    () => new THREE.Vector3(ff.position.x, ff.position.y, ff.position.z),
    [ff.position.x, ff.position.y, ff.position.z]
  );

  useFrame(({ clock }, delta) => {
    const grp = groupRef.current;
    if (!grp) return;
    const moving = grp.position.distanceTo(targetVec) > 0.05;
    grp.position.lerp(targetVec, 1 - Math.exp(-Math.min(delta, 0.1) * 9));
    if (animated) {
      const stride = moving
        ? Math.abs(Math.sin(clock.elapsedTime * 8.5 + ff.id)) * 0.06
        : Math.sin(clock.elapsedTime * 2.1 + ff.id) * 0.018;
      grp.position.y = THREE.MathUtils.lerp(grp.position.y, ff.position.y + stride, 0.35);
      if (beaconRef.current) {
        beaconRef.current.opacity = 0.55 + 0.45 * Math.sin(clock.elapsedTime * 4.5 + ff.id);
      }
    }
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
      onPointerOver={(e) => {
        e.stopPropagation();
        setHoveredObject({
          label: `Responder ${ff.callsign}`,
          category: `Crew • ${ff.state}`,
          detail: `SCBA ${ff.scbaPressureBar} bar • HR ${ff.heartRateBpm} bpm`
        });
      }}
      onPointerOut={(e) => {
        e.stopPropagation();
        setHoveredObject(null);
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
      {/* Thermal Camera Scan Cone for SearchAndRescue / InteriorAttack */}
      {(ff.state === 'SearchAndRescue' || ff.state === 'InteriorAttack') && (
        <mesh position={[0, 1.1, 1.5]} rotation={[Math.PI / 2, 0, 0]}>
          <coneGeometry args={[0.9, 2.4, 14, 1, true]} />
          <meshBasicMaterial
            color={ff.state === 'InteriorAttack' ? '#60a5fa' : '#38bdf8'}
            transparent
            opacity={0.2}
            side={THREE.DoubleSide}
            depthWrite={false}
          />
        </mesh>
      )}
      <mesh position={[0, 0.08, 0]} rotation={[-Math.PI / 2, 0, 0]}>
        <ringGeometry args={[0.45, selected ? 0.85 : 0.65, 24]} />
        <meshBasicMaterial
          ref={beaconRef}
          color={selected ? '#FFFFFF' : badgeColor}
          transparent
          opacity={0.9}
          side={THREE.DoubleSide}
        />
      </mesh>
    </group>
  );
}

interface ProceduralFirefightersProps {
  readonly firefighters: readonly FirefighterState[];
  readonly selectedFloorId: number;
  readonly selectedFirefighterId: number | null;
  readonly floorIsolationOnly: boolean;
  readonly animated?: boolean;
  readonly onSelectFirefighter: (id: number) => void;
}

export const ProceduralFirefighters = memo(function ProceduralFirefighters({
  firefighters,
  selectedFloorId,
  selectedFirefighterId,
  floorIsolationOnly,
  animated = true,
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
          animated={animated}
          onSelect={onSelectFirefighter}
        />
      ))}
    </group>
  );
});
