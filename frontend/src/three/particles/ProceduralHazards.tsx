import { memo, useEffect, useMemo, useRef } from 'react';
import { useFrame } from '@react-three/fiber';
import * as THREE from 'three';
import { createFireShaderMaterial } from '../../materials/fireShader';
import { createGasShaderMaterial } from '../../materials/gasShader';
import { createSmokeShaderMaterial } from '../../materials/smokeShader';
import { useUiStore } from '../../state/useUiStore';
import type { FireHazardCell, GasCloud, SmokePlume } from '../../types/snapshot';
import { buildSeededParticleBuffer } from '../geometryPool';
import { computeSuppressionVisualState } from '../renderers/EventCinematics';

export type HazardParticleLodTier = 'high' | 'medium' | 'low';

interface ProceduralHazardsProps {
  readonly fires: readonly FireHazardCell[];
  readonly smoke: readonly SmokePlume[];
  readonly gasClouds: readonly GasCloud[];
  readonly tick?: number;
  readonly showFire: boolean;
  readonly showSmoke: boolean;
  readonly showGas: boolean;
  readonly selectedFloorId: number;
  readonly floorIsolationOnly: boolean;
  readonly animated: boolean;
  readonly lodTier?: HazardParticleLodTier;
}

function resolveLodScale(lodTier: HazardParticleLodTier): number {
  if (lodTier === 'low') return 0.35;
  if (lodTier === 'medium') return 0.6;
  return 1.0;
}

export const ProceduralHazards = memo(function ProceduralHazards({
  fires,
  smoke,
  gasClouds,
  tick = 0,
  showFire,
  showSmoke,
  showGas,
  selectedFloorId,
  floorIsolationOnly,
  animated,
  lodTier = 'high'
}: ProceduralHazardsProps) {
  const lodScale = resolveLodScale(lodTier);
  const suppression = useMemo(() => computeSuppressionVisualState(tick), [tick]);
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
        geometry: buildSeededParticleBuffer(
          Math.max(16, Math.round(96 * lodScale)),
          fire.radiusM * 0.75,
          0.5,
          fire.id + 10
        ),
        material: createFireShaderMaterial(fire.intensity)
      })),
    [visibleFires, lodScale]
  );

  const smokeRenderers = useMemo(
    () =>
      visibleSmoke.map((plume) => ({
        plume,
        geometry: buildSeededParticleBuffer(
          Math.max(16, Math.round(80 * lodScale)),
          plume.radiusM * 0.7,
          0.8,
          plume.id + 100
        ),
        material: createSmokeShaderMaterial(plume.opacity * suppression.smokeReductionFactor)
      })),
    [visibleSmoke, suppression.smokeReductionFactor, lodScale]
  );

  const gasRenderers = useMemo(
    () =>
      visibleGas.map((cloud) => ({
        cloud,
        geometry: buildSeededParticleBuffer(
          Math.max(16, Math.round(72 * lodScale)),
          cloud.radiusM * 0.8,
          1.4,
          cloud.id + 200
        ),
        material: createGasShaderMaterial(cloud.density)
      })),
    [visibleGas, lodScale]
  );

  const lightRefs = useRef<Array<THREE.PointLight | null>>([]);
  const flameConeRefs = useRef<Array<THREE.Mesh | null>>([]);
  const smokeVolRefs = useRef<Array<THREE.Group | null>>([]);
  const emberRef = useRef<THREE.Points>(null);
  const waterSprayRef = useRef<THREE.Points>(null);
  const steamPlumeRef = useRef<THREE.Points>(null);

  const emberGeometry = useMemo(
    () => buildSeededParticleBuffer(Math.max(16, Math.round(90 * lodScale)), 6.5, 2.8, 901),
    [lodScale]
  );
  const waterGeometry = useMemo(
    () => buildSeededParticleBuffer(Math.max(20, Math.round(110 * lodScale)), 4.2, 2.6, 902),
    [lodScale]
  );
  const steamGeometry = useMemo(
    () => buildSeededParticleBuffer(Math.max(16, Math.round(95 * lodScale)), 5.4, 3.8, 903),
    [lodScale]
  );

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
  const waterMaterial = useMemo(
    () =>
      new THREE.PointsMaterial({
        color: '#7dd3fc',
        size: 0.16,
        transparent: true,
        opacity: 0.82,
        depthWrite: false
      }),
    []
  );
  const steamMaterial = useMemo(
    () =>
      new THREE.PointsMaterial({
        color: '#e2e8f0',
        size: 0.28,
        transparent: true,
        opacity: 0.45,
        depthWrite: false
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
      waterGeometry.dispose();
      waterMaterial.dispose();
      steamGeometry.dispose();
      steamMaterial.dispose();
    };
  }, [
    fireRenderers,
    smokeRenderers,
    gasRenderers,
    emberGeometry,
    emberMaterial,
    waterGeometry,
    waterMaterial,
    steamGeometry,
    steamMaterial
  ]);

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
        pl.intensity =
          3.2 *
          r.fire.intensity *
          flicker *
          (suppression.extinguished ? 0.15 : suppression.flameScale);
      }
      const fc = flameConeRefs.current[idx];
      if (fc) {
        const s = (0.88 + 0.22 * Math.sin(t * 14.0 + idx * 2.1)) * suppression.flameScale;
        const radial = (0.95 + 0.1 * Math.cos(t * 9.0)) * suppression.flameScale;
        fc.scale.set(radial, s, radial);
        fc.rotation.y = t * 1.6 + idx;
      }
    });
    smokeRenderers.forEach((r, idx) => {
      if (r.material.uniforms.uTime) {
        r.material.uniforms.uTime.value = t * (0.9 + r.plume.opacity * 0.35);
      }
      const sg = smokeVolRefs.current[idx];
      if (sg) {
        sg.rotation.y = t * 0.14 + idx;
        sg.position.y = r.plume.position.y + 0.4 + Math.sin(t * 0.8 + idx) * 0.25;
      }
    });
    for (const r of gasRenderers) {
      if (r.material.uniforms.uTime) {
        r.material.uniforms.uTime.value = t;
      }
    }
    if (emberRef.current) {
      emberRef.current.rotation.y += delta * 0.25;
      emberRef.current.position.y = Math.sin(t * 0.9) * 0.28;
    }
    if (waterSprayRef.current) {
      waterMaterial.opacity = 0.82 * suppression.waterSprayIntensity;
      waterSprayRef.current.position.y = 2.6 - ((t * 3.4) % 2.4);
      waterSprayRef.current.rotation.y = -t * 1.8;
    }
    if (steamPlumeRef.current) {
      steamMaterial.opacity = 0.48 * suppression.steamIntensity;
      steamPlumeRef.current.position.y = 0.8 + ((t * 1.2) % 2.2);
      steamPlumeRef.current.rotation.y = t * 0.45;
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
          {/* Volumetric Animated Flame Core + Glowing Heat Base */}
          <mesh
            ref={(el) => {
              flameConeRefs.current[idx] = el;
            }}
            position={[0, Math.max(1.1, fire.radiusM * 0.42), 0]}
          >
            <coneGeometry
              args={[Math.max(0.85, fire.radiusM * 0.38), Math.max(2.2, fire.radiusM * 0.9), 10]}
            />
            <meshStandardMaterial
              color="#ff7a18"
              emissive="#ff4500"
              emissiveIntensity={1.6 * fire.intensity}
              transparent
              opacity={0.78}
              depthWrite={false}
            />
          </mesh>
          <mesh position={[0, 0.08, 0]} rotation={[-Math.PI / 2, 0, 0]}>
            <ringGeometry
              args={[Math.max(0.6, fire.radiusM * 0.28), Math.max(1.8, fire.radiusM * 0.82), 28]}
            />
            <meshBasicMaterial
              color={suppression.coolingRatio > 0.45 ? '#38bdf8' : '#ff3b00'}
              transparent
              opacity={(suppression.extinguished ? 0.22 : 0.45) * fire.intensity}
              side={THREE.DoubleSide}
              depthWrite={false}
            />
          </mesh>
          {suppression.waterSprayIntensity > 0.02 && idx === 0 && (
            <points ref={waterSprayRef} geometry={waterGeometry} material={waterMaterial} />
          )}
          {suppression.steamIntensity > 0.02 && idx === 0 && (
            <points ref={steamPlumeRef} geometry={steamGeometry} material={steamMaterial} />
          )}
          {!suppression.extinguished && (
            <points
              ref={idx === 0 ? emberRef : undefined}
              geometry={emberGeometry}
              material={emberMaterial}
            />
          )}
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
      {smokeRenderers.map(({ plume, geometry, material }, idx) => {
        const smokeColor =
          plume.opacity >= 0.65 ? '#1e293b' : plume.opacity >= 0.35 ? '#64748b' : '#cbd5e1';
        return (
          <group key={`smoke-${plume.id}`}>
            <points
              position={[plume.position.x, plume.position.y, plume.position.z]}
              geometry={geometry}
              material={material}
            />
            <group
              ref={(el) => {
                smokeVolRefs.current[idx] = el;
              }}
              position={[plume.position.x, plume.position.y + 0.5, plume.position.z]}
            >
              {[0, 1, 2].map((puffIdx) => (
                <mesh
                  key={puffIdx}
                  position={[
                    Math.cos(puffIdx * 2.1) * plume.radiusM * 0.26,
                    puffIdx * 0.55,
                    Math.sin(puffIdx * 2.1) * plume.radiusM * 0.26
                  ]}
                >
                  <sphereGeometry
                    args={[Math.max(1.1, plume.radiusM * (0.34 + puffIdx * 0.08)), 10, 10]}
                  />
                  <meshStandardMaterial
                    color={smokeColor}
                    transparent
                    opacity={Math.min(0.46, 0.16 + plume.opacity * 0.32)}
                    roughness={0.95}
                    depthWrite={false}
                  />
                </mesh>
              ))}
            </group>
          </group>
        );
      })}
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
