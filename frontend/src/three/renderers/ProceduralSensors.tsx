import { memo, useMemo } from 'react';
import { useUiStore } from '../../state/useUiStore';
import type { SensorState } from '../../types/snapshot';
import { sensorHealthColor } from '../../utils/colorScale';

interface ProceduralSensorsProps {
  readonly sensors: readonly SensorState[];
  readonly selectedFloorId: number;
  readonly floorIsolationOnly: boolean;
}

const KIND_DISPLAY: Record<SensorState['kind'], string> = {
  Smoke: 'Smoke Detector',
  ThermalCamera: 'Thermal Camera',
  Gas: 'Gas Sensor',
  Radar: 'Radar Sensor',
  Camera: 'Optical Camera'
};

export const ProceduralSensors = memo(function ProceduralSensors({
  sensors,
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
        const col = sensorHealthColor(sensor.health);
        const hoverMeta = {
          label: `${KIND_DISPLAY[sensor.kind]} (${sensor.label})`,
          category: `Sensor • ${sensor.health}`,
          detail: `${sensor.value} ${sensor.unit} • Conf ${Math.round(sensor.confidence * 100)}%`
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
