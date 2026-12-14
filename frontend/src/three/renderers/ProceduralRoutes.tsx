import { memo, useEffect, useMemo, useRef } from 'react';
import { useFrame } from '@react-three/fiber';
import * as THREE from 'three';
import { useUiStore } from '../../state/useUiStore';
import type { SafeRoute } from '../../types/snapshot';
import { routeKindColor } from '../../utils/colorScale';
import { buildRouteTubeGeometry } from '../geometryPool';

interface ProceduralRoutesProps {
  readonly routes: readonly SafeRoute[];
  readonly selectedMissionId: number | null;
  readonly selectedFloorId: number;
  readonly floorIsolationOnly: boolean;
  readonly animated: boolean;
}

export const ProceduralRoutes = memo(function ProceduralRoutes({
  routes,
  selectedMissionId,
  selectedFloorId,
  floorIsolationOnly,
  animated
}: ProceduralRoutesProps) {
  const setHoveredObject = useUiStore((s) => s.setHoveredObject);
  const visible = useMemo(
    () => (floorIsolationOnly ? routes.filter((r) => r.floorId === selectedFloorId) : routes),
    [routes, floorIsolationOnly, selectedFloorId]
  );

  const routeItems = useMemo(
    () =>
      visible.map((route) => {
        const isMissionSelected =
          selectedMissionId !== null && route.missionId === selectedMissionId;
        const geometry = buildRouteTubeGeometry(route.waypoints, isMissionSelected ? 0.24 : 0.14);
        const color = routeKindColor(route.kind);
        const material = new THREE.MeshStandardMaterial({
          color,
          emissive: color,
          emissiveIntensity: isMissionSelected ? 0.85 : 0.4,
          transparent: true,
          opacity: isMissionSelected ? 0.98 : 0.72
        });
        return { route, geometry, material, isMissionSelected };
      }),
    [visible, selectedMissionId]
  );

  useEffect(() => {
    return () => {
      for (const item of routeItems) {
        item.geometry.dispose();
        item.material.dispose();
      }
    };
  }, [routeItems]);

  const arrowRefs = useRef<Array<THREE.Mesh | null>>([]);

  useFrame(({ clock }) => {
    if (!animated) {
      return;
    }
    const t = clock.elapsedTime;
    const pulse = 0.55 + 0.35 * Math.sin(t * 3.0);
    routeItems.forEach((item, idx) => {
      if (item.isMissionSelected) {
        item.material.emissiveIntensity = 0.55 + pulse * 0.45;
      }
      const arrow = arrowRefs.current[idx];
      const pts = item.route.waypoints;
      if (arrow && pts.length >= 2) {
        const progress = (t * 0.25 + idx * 0.17) % 1;
        const segFloat = progress * (pts.length - 1);
        const segIdx = Math.min(pts.length - 2, Math.floor(segFloat));
        const localT = segFloat - segIdx;
        const a = pts[segIdx]!;
        const b = pts[segIdx + 1]!;
        arrow.position.set(
          THREE.MathUtils.lerp(a.x, b.x, localT),
          THREE.MathUtils.lerp(a.y, b.y, localT) + 0.35,
          THREE.MathUtils.lerp(a.z, b.z, localT)
        );
        arrow.lookAt(b.x, b.y + 0.35, b.z);
        arrow.rotateX(Math.PI / 2);
      }
    });
  });

  return (
    <group name="procedural-routes">
      {routeItems.map((item, idx) => (
        <group key={item.route.id}>
          <mesh
            geometry={item.geometry}
            material={item.material}
            onPointerOver={(e) => {
              e.stopPropagation();
              setHoveredObject({
                label: item.route.label || `${item.route.kind} Safe Route #${item.route.id}`,
                category: 'Navigation Path',
                detail: `${item.route.totalDistanceM.toFixed(1)}m • ETA ${Math.round(item.route.estimatedTimeS)}s • Max Hazard ${Math.round(item.route.maxHazard * 100)}%`,
                status: item.isMissionSelected ? 'Selected Mission' : 'Active Path'
              });
            }}
            onPointerOut={(e) => {
              e.stopPropagation();
              setHoveredObject(null);
            }}
          />
          {item.route.waypoints.length >= 2 && (
            <mesh
              ref={(el) => {
                arrowRefs.current[idx] = el;
              }}
              position={[
                item.route.waypoints[0]!.x,
                item.route.waypoints[0]!.y + 0.35,
                item.route.waypoints[0]!.z
              ]}
            >
              <coneGeometry args={[0.45, 1.1, 8]} />
              <meshStandardMaterial
                color={routeKindColor(item.route.kind)}
                emissive={routeKindColor(item.route.kind)}
                emissiveIntensity={0.85}
              />
            </mesh>
          )}
        </group>
      ))}
    </group>
  );
});
