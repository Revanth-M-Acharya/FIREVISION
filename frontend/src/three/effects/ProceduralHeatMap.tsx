import { memo, useEffect, useMemo } from 'react';
import { useFrame } from '@react-three/fiber';
import { createHeatMapShaderMaterial } from '../../materials/heatMapShader';
import type { HeatCell } from '../../types/snapshot';

interface ProceduralHeatMapProps {
  readonly heatCells: readonly HeatCell[];
  readonly selectedFloorId: number;
  readonly floorIsolationOnly: boolean;
  readonly animated: boolean;
}

export const ProceduralHeatMap = memo(function ProceduralHeatMap({
  heatCells,
  selectedFloorId,
  floorIsolationOnly,
  animated
}: ProceduralHeatMapProps) {
  const visible = useMemo(
    () => (floorIsolationOnly ? heatCells.filter((h) => h.floorId === selectedFloorId) : heatCells),
    [heatCells, floorIsolationOnly, selectedFloorId]
  );

  const items = useMemo(
    () =>
      visible.map((cell) => ({
        cell,
        material: createHeatMapShaderMaterial(cell.normalizedHeat)
      })),
    [visible]
  );

  useEffect(() => {
    return () => {
      for (const item of items) {
        item.material.dispose();
      }
    };
  }, [items]);

  useFrame(({ clock }) => {
    if (!animated) {
      return;
    }
    const t = clock.elapsedTime;
    for (const item of items) {
      if (item.material.uniforms.uTime) {
        item.material.uniforms.uTime.value = t;
      }
    }
  });

  return (
    <group name="procedural-heatmap">
      {items.map(({ cell, material }) => (
        <mesh
          key={`heat-${cell.id}`}
          position={[cell.center.x, cell.center.y + 0.05, cell.center.z]}
          rotation={[-Math.PI / 2, 0, 0]}
          material={material}
        >
          <planeGeometry args={[cell.widthM, cell.depthM]} />
        </mesh>
      ))}
    </group>
  );
});
