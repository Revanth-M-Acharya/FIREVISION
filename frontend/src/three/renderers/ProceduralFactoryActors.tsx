import { memo, useMemo, useRef } from 'react';
import { useFrame } from '@react-three/fiber';
import * as THREE from 'three';
import type {
  BaselineFactoryState,
  FactoryActorRole,
  FactoryPersonnelActor,
  FactoryVehicleActor
} from '../../simulation/BaselineFactoryLifeEngine';
import { useUiStore } from '../../state/useUiStore';

interface ProceduralFactoryActorsProps {
  readonly factoryState: BaselineFactoryState;
  readonly selectedFloorId: number;
  readonly floorIsolationOnly: boolean;
  readonly animated: boolean;
}

const ROLE_COLORS: Record<FactoryActorRole, string> = {
  Reception: '#38bdf8',
  Security: '#1d4ed8',
  ControlOperator: '#a855f7',
  WarehouseWorker: '#f59e0b',
  Maintenance: '#ea580c',
  Engineer: '#10b981',
  AssemblyWorker: '#22c55e',
  Inspector: '#eab308',
  Researcher: '#06b6d4',
  Visitor: '#cbd5e1'
};

function PersonnelMesh({
  actor,
  animated
}: {
  readonly actor: FactoryPersonnelActor;
  readonly animated: boolean;
}) {
  const groupRef = useRef<THREE.Group>(null);
  const scratchTarget = useMemo(() => new THREE.Vector3(), []);
  const setHoveredObject = useUiStore((s) => s.setHoveredObject);
  const vestColor = ROLE_COLORS[actor.role];

  useFrame(({ clock }, delta) => {
    const grp = groupRef.current;
    if (!grp) return;
    scratchTarget.set(actor.position.x, actor.position.y, actor.position.z);
    const moving = grp.position.distanceTo(scratchTarget) > 0.04;
    grp.position.lerp(scratchTarget, 1 - Math.exp(-Math.min(delta, 0.1) * 7.5));
    grp.rotation.y = actor.headingRad;
    if (animated && moving) {
      grp.position.y = actor.position.y + Math.abs(Math.sin(clock.elapsedTime * 7.0)) * 0.04;
    }
  });

  return (
    <group
      ref={groupRef}
      position={[actor.position.x, actor.position.y, actor.position.z]}
      onPointerOver={(e) => {
        e.stopPropagation();
        setHoveredObject({
          label: `${actor.name} (${actor.role})`,
          category: `Factory Staff • ${actor.department}`,
          detail: `${actor.job} → ${actor.destination} [${actor.scheduleSlot}]`,
          status: actor.status
        });
      }}
      onPointerOut={(e) => {
        e.stopPropagation();
        setHoveredObject(null);
      }}
    >
      {/* Torso / High-vis Vest */}
      <mesh position={[0, 0.85, 0]} castShadow>
        <capsuleGeometry args={[0.22, 0.56, 4, 8]} />
        <meshStandardMaterial color={vestColor} roughness={0.45} metalness={0.12} />
      </mesh>
      {/* Hardhat / Head */}
      <mesh position={[0, 1.48, 0]} castShadow>
        <sphereGeometry args={[0.16, 10, 10]} />
        <meshStandardMaterial
          color={actor.role === 'Visitor' ? '#f8fafc' : '#facc15'}
          roughness={0.3}
        />
      </mesh>
    </group>
  );
}

function VehicleMesh({
  vehicle,
  animated
}: {
  readonly vehicle: FactoryVehicleActor;
  readonly animated: boolean;
}) {
  const groupRef = useRef<THREE.Group>(null);
  const beaconRef = useRef<THREE.MeshStandardMaterial>(null);
  const scratchTarget = useMemo(() => new THREE.Vector3(), []);
  const setHoveredObject = useUiStore((s) => s.setHoveredObject);

  useFrame(({ clock }, delta) => {
    const grp = groupRef.current;
    if (grp) {
      scratchTarget.set(vehicle.position.x, vehicle.position.y, vehicle.position.z);
      grp.position.lerp(scratchTarget, 1 - Math.exp(-Math.min(delta, 0.1) * 6.5));
      grp.rotation.y = vehicle.headingRad;
    }
    if (animated && beaconRef.current) {
      beaconRef.current.emissiveIntensity = 0.7 + 0.9 * Math.abs(Math.sin(clock.elapsedTime * 5.0));
    }
  });

  const isForklift = vehicle.kind === 'Forklift';
  const bodyColor = isForklift ? '#d97706' : vehicle.kind === 'AGV' ? '#0f766e' : '#475569';

  return (
    <group
      ref={groupRef}
      position={[vehicle.position.x, vehicle.position.y, vehicle.position.z]}
      onPointerOver={(e) => {
        e.stopPropagation();
        setHoveredObject({
          label: `${vehicle.callsign} (${vehicle.kind})`,
          category: 'Automated Material Flow',
          detail: `${vehicle.job} → ${vehicle.destination} • Payload: ${vehicle.payloadLabel}`,
          status: vehicle.status
        });
      }}
      onPointerOut={(e) => {
        e.stopPropagation();
        setHoveredObject(null);
      }}
    >
      {/* Chassis */}
      <mesh position={[0, 0.28, 0]} castShadow receiveShadow>
        <boxGeometry args={isForklift ? [1.2, 0.56, 2.0] : [1.1, 0.34, 1.7]} />
        <meshStandardMaterial color={bodyColor} roughness={0.38} metalness={0.55} />
      </mesh>
      {/* Payload Crate */}
      <mesh position={[0, isForklift ? 0.85 : 0.64, isForklift ? 0.9 : 0]} castShadow>
        <boxGeometry args={[0.85, 0.42, 0.85]} />
        <meshStandardMaterial color="#94a3b8" roughness={0.6} metalness={0.25} />
      </mesh>
      {/* Forklift Mast */}
      {isForklift && (
        <mesh position={[0, 1.15, 0.88]} castShadow>
          <boxGeometry args={[0.7, 2.1, 0.14]} />
          <meshStandardMaterial color="#1f2937" roughness={0.4} metalness={0.75} />
        </mesh>
      )}
      {/* Safety Beacon */}
      <mesh position={[0, isForklift ? 2.25 : 0.92, isForklift ? -0.4 : 0]}>
        <cylinderGeometry args={[0.08, 0.08, 0.12, 8]} />
        <meshStandardMaterial
          ref={beaconRef}
          color="#f59e0b"
          emissive="#f59e0b"
          emissiveIntensity={1.2}
          toneMapped={false}
        />
      </mesh>
    </group>
  );
}

export const ProceduralFactoryActors = memo(function ProceduralFactoryActors({
  factoryState,
  selectedFloorId,
  floorIsolationOnly,
  animated
}: ProceduralFactoryActorsProps) {
  const visiblePersonnel = useMemo(
    () =>
      floorIsolationOnly
        ? factoryState.personnel.filter((p) => p.floorId === selectedFloorId)
        : factoryState.personnel,
    [factoryState.personnel, floorIsolationOnly, selectedFloorId]
  );

  const visibleVehicles = useMemo(
    () =>
      floorIsolationOnly
        ? factoryState.vehicles.filter((v) => v.floorId === selectedFloorId)
        : factoryState.vehicles,
    [factoryState.vehicles, floorIsolationOnly, selectedFloorId]
  );

  return (
    <group name="baseline-factory-actors">
      {visiblePersonnel.map((actor) => (
        <PersonnelMesh key={actor.id} actor={actor} animated={animated} />
      ))}
      {visibleVehicles.map((vehicle) => (
        <VehicleMesh key={vehicle.id} vehicle={vehicle} animated={animated} />
      ))}
    </group>
  );
});
