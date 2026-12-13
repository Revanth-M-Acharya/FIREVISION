import { memo, useEffect, useMemo } from 'react';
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

  useFrame(({ clock }) => {
    if (!animated) {
      return;
    }
    const pulse = 0.55 + 0.35 * Math.sin(clock.elapsedTime * 3.0);
    for (const item of routeItems) {
      if (item.isMissionSelected) {
        item.material.emissiveIntensity = 0.55 + pulse * 0.45;
      }
    }
  });

  return (
    <group name="procedural-routes">
      {routeItems.map((item) => (
        <mesh
          key={item.route.id}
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
      ))}
    </group>
  );
});
