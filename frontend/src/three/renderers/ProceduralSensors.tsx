import { memo, useMemo } from 'react';
import type { SensorState } from '../../types/snapshot';
import { sensorHealthColor } from '../../utils/colorScale';

interface ProceduralSensorsProps {
  readonly sensors: readonly SensorState[];
  readonly selectedFloorId: number;
  readonly floorIsolationOnly: boolean;
}

export const ProceduralSensors = memo(function ProceduralSensors({
  sensors,
  selectedFloorId,
  floorIsolationOnly
}: ProceduralSensorsProps) {
  const visible = useMemo(
    () => (floorIsolationOnly ? sensors.filter((s) => s.floorId === selectedFloorId) : sensors),
    [sensors, floorIsolationOnly, selectedFloorId]
  );

  return (
    <group name="procedural-sensors">
      {visible.map((sensor) => {
        const col = sensorHealthColor(sensor.health);
        return (
          <group
            key={sensor.id}
            position={[sensor.position.x, sensor.position.y, sensor.position.z]}
          >
            {sensor.kind === 'Smoke' && (
              <mesh>
                <cylinderGeometry args={[0.32, 0.36, 0.24, 16]} />
                <meshStandardMaterial color={col} emissive={col} emissiveIntensity={0.35} />
              </mesh>
            )}
            {sensor.kind === 'ThermalCamera' && (
              <mesh>
                <boxGeometry args={[0.48, 0.32, 0.48]} />
                <meshStandardMaterial color={col} emissive={col} emissiveIntensity={0.4} />
              </mesh>
            )}
            {sensor.kind === 'Gas' && (
              <mesh>
                <sphereGeometry args={[0.3, 14, 14]} />
                <meshStandardMaterial color={col} emissive={col} emissiveIntensity={0.4} />
              </mesh>
            )}
            {sensor.kind === 'Radar' && (
              <mesh rotation={[Math.PI, 0, 0]}>
                <coneGeometry args={[0.34, 0.55, 16]} />
                <meshStandardMaterial color={col} emissive={col} emissiveIntensity={0.35} />
              </mesh>
            )}
            {sensor.kind === 'Camera' && (
              <mesh>
                <boxGeometry args={[0.36, 0.24, 0.56]} />
                <meshStandardMaterial color={col} emissive={col} emissiveIntensity={0.35} />
              </mesh>
            )}
          </group>
        );
      })}
    </group>
  );
});
