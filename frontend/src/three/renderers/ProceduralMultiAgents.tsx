import { memo, useMemo, useRef } from 'react';
import { useFrame } from '@react-three/fiber';
import * as THREE from 'three';
import type { MultiAgentUnit } from '../../simulation/MultiAgentResponseEngine';
import { useUiStore } from '../../state/useUiStore';

interface ProceduralMultiAgentsProps {
  readonly agents: readonly MultiAgentUnit[];
  readonly selectedFloorId: number;
  readonly floorIsolationOnly: boolean;
  readonly animated: boolean;
}

function SupportAgentMesh({
  agent,
  animated
}: {
  readonly agent: MultiAgentUnit;
  readonly animated: boolean;
}) {
  const groupRef = useRef<THREE.Group>(null);
  const beaconRef = useRef<THREE.MeshStandardMaterial>(null);
  const scratchTarget = useMemo(() => new THREE.Vector3(), []);
  const setHoveredObject = useUiStore((s) => s.setHoveredObject);

  useFrame(({ clock }, delta) => {
    const grp = groupRef.current;
    if (grp) {
      scratchTarget.set(agent.position.x, agent.position.y, agent.position.z);
      grp.position.lerp(scratchTarget, 1 - Math.exp(-Math.min(delta, 0.1) * 7.5));
    }
    if (animated && beaconRef.current) {
      beaconRef.current.emissiveIntensity = 0.8 + 0.9 * Math.abs(Math.sin(clock.elapsedTime * 5.2));
    }
  });

  const isRobot = agent.agency === 'Robotics';
  const color = isRobot ? '#06b6d4' : agent.agency === 'Medical' ? '#10b981' : '#3b82f6';

  return (
    <group
      ref={groupRef}
      position={[agent.position.x, agent.position.y, agent.position.z]}
      onPointerOver={(e) => {
        e.stopPropagation();
        setHoveredObject({
          label: `${agent.callsign} (${agent.agency})`,
          category: `Multi-Agent • ${agent.assignedTaskId}`,
          detail: agent.roleSummary,
          status: agent.status
        });
      }}
      onPointerOut={(e) => {
        e.stopPropagation();
        setHoveredObject(null);
      }}
    >
      {isRobot ? (
        <>
          <mesh position={[0, 0.28, 0]} castShadow>
            <boxGeometry args={[1.05, 0.4, 1.35]} />
            <meshStandardMaterial color="#1e293b" roughness={0.35} metalness={0.75} />
          </mesh>
          <mesh position={[0, 0.65, 0]} castShadow>
            <cylinderGeometry args={[0.24, 0.3, 0.34, 12]} />
            <meshStandardMaterial color={color} roughness={0.3} metalness={0.5} />
          </mesh>
          <mesh position={[0, 0.92, 0]}>
            <sphereGeometry args={[0.1, 8, 8]} />
            <meshStandardMaterial
              ref={beaconRef}
              color="#22d3ee"
              emissive="#22d3ee"
              emissiveIntensity={1.4}
              toneMapped={false}
            />
          </mesh>
        </>
      ) : (
        <>
          <mesh position={[0, 0.85, 0]} castShadow>
            <capsuleGeometry args={[0.24, 0.62, 4, 8]} />
            <meshStandardMaterial color={color} roughness={0.45} metalness={0.15} />
          </mesh>
          <mesh position={[0, 1.5, 0]} castShadow>
            <sphereGeometry args={[0.17, 10, 10]} />
            <meshStandardMaterial color="#f8fafc" roughness={0.3} />
          </mesh>
        </>
      )}
    </group>
  );
}

export const ProceduralMultiAgents = memo(function ProceduralMultiAgents({
  agents,
  selectedFloorId,
  floorIsolationOnly,
  animated
}: ProceduralMultiAgentsProps) {
  const visible = useMemo(
    () => (floorIsolationOnly ? agents.filter((a) => a.floorId === selectedFloorId) : agents),
    [agents, floorIsolationOnly, selectedFloorId]
  );

  return (
    <group name="multi-agent-support-units">
      {visible.map((agent) => (
        <SupportAgentMesh key={agent.id} agent={agent} animated={animated} />
      ))}
    </group>
  );
});
