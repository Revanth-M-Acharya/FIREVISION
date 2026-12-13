import { memo, useMemo } from 'react';
import type { SensorReactionInfo } from '../../simulation/MultiStageDetectionEngine';
import { useUiStore } from '../../state/useUiStore';
import type { SensorState } from '../../types/snapshot';
import { sensorHealthColor } from '../../utils/colorScale';

interface ProceduralSensorsProps {
  readonly sensors: readonly SensorState[];
  readonly sensorReactions?: Readonly<Record<number, SensorReactionInfo>>;
  readonly selectedFloorId: number;
  readonly floorIsolationOnly: boolean;
}

const REACTION_RING_COLOR: Record<SensorReactionInfo['reaction'], string> = {
  Normal: '#2E8B57',
  PreAlarm: '#F59E0B',
  Triggered: '#EF4444',
  CrossValidated: '#DC2626',
  Degraded: '#D97706',
  Conflicting: '#FB923C'
};

const KIND_DISPLAY: Record<SensorState['kind'], string> = {
  Smoke: 'Smoke Detector',
  ThermalCamera: 'Thermal Camera',
  Gas: 'Gas Sensor',
  Radar: 'Radar Sensor',
  Camera: 'Optical Camera'
};

export const ProceduralSensors = memo(function ProceduralSensors({
  sensors,
  sensorReactions,
  selectedFloorId,
  floorIsolationOnly
}: ProceduralSensorsProps) {
  const setHoveredObject = useUiStore((s) => s.setHoveredObject);
  const visible = useMemo(
    () => (floorIsolationOnly ? sensors.filter((s) => s.floorId === selectedFloorId) : sensors),
    [sensors, floorIsolationOnly, selectedFloorId]
  );

  return (
    <group name="procedural-sensors">
      {visible.map((sensor) => {
        const reactionInfo = sensorReactions?.[sensor.id];
        const reaction = reactionInfo?.reaction ?? 'Normal';
        const col =
          reaction === 'Normal' ? sensorHealthColor(sensor.health) : REACTION_RING_COLOR[reaction];
        const activeAlert = reaction !== 'Normal';
        const hoverMeta = {
          label: `${KIND_DISPLAY[sensor.kind]} (${sensor.label})`,
          category: `Sensor • ${sensor.health}`,
          detail: reactionInfo
            ? `${reactionInfo.summary} • Conf ${Math.round(sensor.confidence * 100)}%`
            : `${sensor.value} ${sensor.unit} • Conf ${Math.round(sensor.confidence * 100)}%`,
          status: reaction
        };
        return (
          <group
            key={sensor.id}
            position={[sensor.position.x, sensor.position.y, sensor.position.z]}
            onPointerOver={(e) => {
              e.stopPropagation();
              setHoveredObject(hoverMeta);
            }}
            onPointerOut={(e) => {
              e.stopPropagation();
              setHoveredObject(null);
            }}
          >
            {activeAlert && (
              <mesh position={[0, -0.22, 0]} rotation={[-Math.PI / 2, 0, 0]}>
                <ringGeometry args={[0.55, 0.82, 20]} />
                <meshStandardMaterial
                  color={col}
                  emissive={col}
                  emissiveIntensity={reaction === 'CrossValidated' ? 1.6 : 1.1}
                  transparent
                  opacity={0.85}
                />
              </mesh>
            )}
            {sensor.kind === 'Smoke' && (
              <mesh>
                <cylinderGeometry args={[0.38, 0.42, 0.28, 16]} />
                <meshStandardMaterial color={col} emissive={col} emissiveIntensity={0.4} />
              </mesh>
            )}
            {sensor.kind === 'ThermalCamera' && (
              <mesh>
                <boxGeometry args={[0.56, 0.36, 0.56]} />
                <meshStandardMaterial color={col} emissive={col} emissiveIntensity={0.45} />
              </mesh>
            )}
            {sensor.kind === 'Gas' && (
              <mesh>
                <sphereGeometry args={[0.36, 14, 14]} />
                <meshStandardMaterial color={col} emissive={col} emissiveIntensity={0.45} />
              </mesh>
            )}
            {sensor.kind === 'Radar' && (
              <mesh rotation={[Math.PI, 0, 0]}>
                <coneGeometry args={[0.4, 0.65, 16]} />
                <meshStandardMaterial color={col} emissive={col} emissiveIntensity={0.4} />
              </mesh>
            )}
            {sensor.kind === 'Camera' && (
              <mesh>
                <boxGeometry args={[0.42, 0.28, 0.64]} />
                <meshStandardMaterial color={col} emissive={col} emissiveIntensity={0.4} />
              </mesh>
            )}
          </group>
        );
      })}
    </group>
  );
});
