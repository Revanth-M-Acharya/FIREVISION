import { memo, useEffect, useMemo, useRef } from 'react';
import { useFrame } from '@react-three/fiber';
import * as THREE from 'three';
import { createFireShaderMaterial } from '../../materials/fireShader';
import { createGasShaderMaterial } from '../../materials/gasShader';
import { createSmokeShaderMaterial } from '../../materials/smokeShader';
import { useUiStore } from '../../state/useUiStore';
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
  const setHoveredObject = useUiStore((s) => s.setHoveredObject);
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

  const lightRefs = useRef<Array<THREE.PointLight | null>>([]);
  const emberRef = useRef<THREE.Points>(null);

  const emberGeometry = useMemo(() => buildSeededParticleBuffer(90, 6.5, 2.8, 901), []);
  const emberMaterial = useMemo(
    () =>
      new THREE.PointsMaterial({
        color: '#fb923c',
        size: 0.14,
        transparent: true,
        opacity: 0.72,
        depthWrite: false,
        blending: THREE.AdditiveBlending
      }),
    []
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
      emberGeometry.dispose();
      emberMaterial.dispose();
    };
  }, [fireRenderers, smokeRenderers, gasRenderers, emberGeometry, emberMaterial]);

  useFrame(({ clock }, delta) => {
    if (!animated) {
      return;
    }
    const t = clock.elapsedTime;
    fireRenderers.forEach((r, idx) => {
      if (r.material.uniforms.uTime) {
        r.material.uniforms.uTime.value = t;
      }
      const pl = lightRefs.current[idx];
      if (pl) {
        const flicker = 0.8 + 0.2 * Math.sin(t * 12.1 + idx * 1.9) * Math.cos(t * 6.3 + idx);
        pl.intensity = 2.6 * r.fire.intensity * flicker;
      }
    });
    for (const r of smokeRenderers) {
      if (r.material.uniforms.uTime) {
        r.material.uniforms.uTime.value = t * (0.9 + r.plume.opacity * 0.35);
      }
    }
    for (const r of gasRenderers) {
      if (r.material.uniforms.uTime) {
        r.material.uniforms.uTime.value = t;
      }
    }
    if (emberRef.current) {
      emberRef.current.rotation.y += delta * 0.25;
      emberRef.current.position.y = Math.sin(t * 0.9) * 0.28;
    }
  });

  return (
    <group name="procedural-hazards">
      {fireRenderers.map(({ fire, geometry, material }, idx) => (
        <group
          key={`fire-${fire.id}`}
          position={[fire.position.x, fire.position.y, fire.position.z]}
        >
          <points geometry={geometry} material={material} />
          <points
            ref={idx === 0 ? emberRef : undefined}
            geometry={emberGeometry}
            material={emberMaterial}
          />
          <pointLight
            ref={(el) => {
              lightRefs.current[idx] = el;
            }}
            color="#ff6d1f"
            intensity={2.4 * fire.intensity}
            distance={fire.radiusM * 5.5}
          />
          <mesh
            position={[0, 0.8, 0]}
            onPointerOver={(e) => {
              e.stopPropagation();
              setHoveredObject({
                label: `Thermal Fire Seat #${fire.id}`,
                category: 'Active Hazard',
                detail: `Floor #${fire.floorId} • Intensity ${Math.round(fire.intensity * 100)}% • Radius ${fire.radiusM.toFixed(1)}m`,
                status: fire.intensity > 0.65 ? 'Critical Flame' : 'Active Combustion'
              });
            }}
            onPointerOut={(e) => {
              e.stopPropagation();
              setHoveredObject(null);
            }}
          >
            <sphereGeometry args={[Math.max(1.2, fire.radiusM * 0.45), 8, 8]} />
            <meshBasicMaterial transparent opacity={0} depthWrite={false} />
          </mesh>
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
