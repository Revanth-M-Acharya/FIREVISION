import { memo, useEffect, useMemo } from 'react';
import { useFrame } from '@react-three/fiber';
import { createFireShaderMaterial } from '../../materials/fireShader';
import { createGasShaderMaterial } from '../../materials/gasShader';
import { createSmokeShaderMaterial } from '../../materials/smokeShader';
import type { FireHazardCell, GasCloud, SmokePlume } from '../../types/snapshot';
import { buildSeededParticleBuffer } from '../geometryPool';

interface ProceduralHazardsProps {
  readonly fires: readonly FireHazardCell[];
  readonly smoke: readonly SmokePlume[];
  readonly gasClouds: readonly GasCloud[];
  readonly showFire: boolean;
  readonly showSmoke: boolean;
  readonly showGas: boolean;
  readonly selectedFloorId: number;
  readonly floorIsolationOnly: boolean;
  readonly animated: boolean;
}

export const ProceduralHazards = memo(function ProceduralHazards({
  fires,
  smoke,
  gasClouds,
  showFire,
  showSmoke,
  showGas,
  selectedFloorId,
  floorIsolationOnly,
  animated
}: ProceduralHazardsProps) {
  const visibleFires = useMemo(
    () =>
      showFire
        ? floorIsolationOnly
          ? fires.filter((f) => f.floorId === selectedFloorId)
          : fires
        : [],
    [fires, showFire, floorIsolationOnly, selectedFloorId]
  );

  const visibleSmoke = useMemo(
    () =>
      showSmoke
        ? floorIsolationOnly
          ? smoke.filter((s) => s.floorId === selectedFloorId)
          : smoke
        : [],
    [smoke, showSmoke, floorIsolationOnly, selectedFloorId]
  );

  const visibleGas = useMemo(
    () =>
      showGas
        ? floorIsolationOnly
          ? gasClouds.filter((g) => g.floorId === selectedFloorId)
          : gasClouds
        : [],
    [gasClouds, showGas, floorIsolationOnly, selectedFloorId]
  );

  const fireRenderers = useMemo(
    () =>
      visibleFires.map((fire) => ({
        fire,
        geometry: buildSeededParticleBuffer(96, fire.radiusM * 0.75, 0.5, fire.id + 10),
        material: createFireShaderMaterial(fire.intensity)
      })),
    [visibleFires]
  );

  const smokeRenderers = useMemo(
    () =>
      visibleSmoke.map((plume) => ({
        plume,
        geometry: buildSeededParticleBuffer(80, plume.radiusM * 0.7, 0.8, plume.id + 100),
        material: createSmokeShaderMaterial(plume.opacity)
      })),
    [visibleSmoke]
  );

  const gasRenderers = useMemo(
    () =>
      visibleGas.map((cloud) => ({
        cloud,
        geometry: buildSeededParticleBuffer(72, cloud.radiusM * 0.8, 1.4, cloud.id + 200),
        material: createGasShaderMaterial(cloud.density)
      })),
    [visibleGas]
  );

  useEffect(() => {
    return () => {
      for (const r of fireRenderers) {
        r.geometry.dispose();
        r.material.dispose();
      }
      for (const r of smokeRenderers) {
        r.geometry.dispose();
        r.material.dispose();
      }
      for (const r of gasRenderers) {
        r.geometry.dispose();
        r.material.dispose();
      }
    };
  }, [fireRenderers, smokeRenderers, gasRenderers]);

  useFrame(({ clock }) => {
    if (!animated) {
      return;
    }
    const t = clock.elapsedTime;
    for (const r of fireRenderers) {
      if (r.material.uniforms.uTime) {
        r.material.uniforms.uTime.value = t;
      }
    }
    for (const r of smokeRenderers) {
      if (r.material.uniforms.uTime) {
        r.material.uniforms.uTime.value = t;
      }
    }
    for (const r of gasRenderers) {
      if (r.material.uniforms.uTime) {
        r.material.uniforms.uTime.value = t;
      }
    }
  });

  return (
    <group name="procedural-hazards">
      {fireRenderers.map(({ fire, geometry, material }) => (
        <group
          key={`fire-${fire.id}`}
          position={[fire.position.x, fire.position.y, fire.position.z]}
        >
          <points geometry={geometry} material={material} />
          <pointLight
            color="#ff6d1f"
            intensity={2.4 * fire.intensity}
            distance={fire.radiusM * 5}
          />
        </group>
      ))}
      {smokeRenderers.map(({ plume, geometry, material }) => (
        <points
          key={`smoke-${plume.id}`}
          position={[plume.position.x, plume.position.y, plume.position.z]}
          geometry={geometry}
          material={material}
        />
      ))}
      {gasRenderers.map(({ cloud, geometry, material }) => (
        <points
          key={`gas-${cloud.id}`}
          position={[cloud.position.x, cloud.position.y, cloud.position.z]}
          geometry={geometry}
          material={material}
        />
      ))}
    </group>
  );
});
