import { Component, Suspense, useEffect, useMemo, type ReactNode } from 'react';
import { useGLTF } from '@react-three/drei';
import * as THREE from 'three';
import type { BuildingModel } from '../../types/snapshot';
import { STATIC_MODEL_MANIFEST, type StaticModelAssetSpec } from '../assets/staticModelManifest';

class GlbErrorBoundary extends Component<
  { readonly children: ReactNode },
  { readonly hasError: boolean }
> {
  state = { hasError: false };

  static getDerivedStateFromError() {
    return { hasError: true };
  }

  render() {
    if (this.state.hasError) {
      return null;
    }
    return this.props.children;
  }
}

interface SingleStaticAssetProps {
  readonly spec: StaticModelAssetSpec;
  readonly position: readonly [number, number, number];
  readonly rotationY?: number;
  readonly scaleMultiplier?: number;
}

function GlbInstance({
  spec,
  position,
  rotationY = 0,
  scaleMultiplier = 1
}: SingleStaticAssetProps) {
  const gltf = useGLTF(spec.url);
  const scale = spec.defaultScale * scaleMultiplier;

  const clonedScene = useMemo(() => {
    const clone = gltf.scene.clone(true);
    clone.traverse((obj) => {
      if ((obj as THREE.Mesh).isMesh) {
        const mesh = obj as THREE.Mesh;
        mesh.castShadow = true;
        mesh.receiveShadow = true;
      }
    });
    return clone;
  }, [gltf.scene]);

  useEffect(() => {
    return () => {
      clonedScene.traverse((obj) => {
        if ((obj as THREE.Mesh).isMesh) {
          const mesh = obj as THREE.Mesh;
          mesh.geometry = new THREE.BufferGeometry();
        }
      });
    };
  }, [clonedScene]);

  return (
    <primitive
      object={clonedScene}
      position={[position[0], position[1] + spec.groundOffsetY * scale, position[2]]}
      rotation={[0, rotationY, 0]}
      scale={[scale, scale, scale]}
    />
  );
}

interface StaticPropModelsProps {
  readonly building: BuildingModel;
  readonly selectedFloorId: number;
  readonly floorIsolationOnly: boolean;
}

export function StaticPropModels({
  building,
  selectedFloorId,
  floorIsolationOnly
}: StaticPropModelsProps) {
  const groundFloor = building.floors[0];
  const topFloor = building.floors[building.floors.length - 1];
  const fp = groundFloor?.footprint ?? { x: 0, y: 0, widthM: 48, heightM: 32 };

  const visibleFloorIds = useMemo(() => {
    if (floorIsolationOnly) {
      return new Set([selectedFloorId]);
    }
    return new Set(building.floors.map((f) => f.id));
  }, [building.floors, floorIsolationOnly, selectedFloorId]);

  const groundVisible = groundFloor ? visibleFloorIds.has(groundFloor.id) : true;
  const roofVisible = topFloor ? visibleFloorIds.has(topFloor.id) : true;

  const consolePlacements = useMemo(() => {
    const items: Array<{ key: string; pos: [number, number, number]; rot: number }> = [];
    for (const room of building.rooms) {
      if (!visibleFloorIds.has(room.floorId)) continue;
      const t = room.type.toLowerCase();
      const l = room.label.toLowerCase();
      if (
        t.includes('server') ||
        t.includes('utility') ||
        t.includes('security') ||
        l.includes('lobby')
      ) {
        const floor = building.floors.find((f) => f.id === room.floorId);
        if (!floor || room.boundary.length === 0) continue;
        const cx = room.boundary.reduce((s, p) => s + p.x, 0) / room.boundary.length;
        const cz = room.boundary.reduce((s, p) => s + p.y, 0) / room.boundary.length;
        items.push({
          key: `console-${room.id}`,
          pos: [cx + 1.4, floor.elevationM, cz - 1.2],
          rot: Math.PI * 0.25
        });
      }
    }
    return items.slice(0, 3);
  }, [building.floors, building.rooms, visibleFloorIds]);

  const relayPlacements = useMemo(() => {
    const items: Array<{ key: string; pos: [number, number, number]; rot: number }> = [];
    for (const room of building.rooms) {
      if (!visibleFloorIds.has(room.floorId)) continue;
      const t = room.type.toLowerCase();
      const l = room.label.toLowerCase();
      if (
        t.includes('utility') ||
        t.includes('server') ||
        t.includes('mech') ||
        l.includes('utility')
      ) {
        const floor = building.floors.find((f) => f.id === room.floorId);
        if (!floor || room.boundary.length === 0) continue;
        const cx = room.boundary.reduce((s, p) => s + p.x, 0) / room.boundary.length;
        const cz = room.boundary.reduce((s, p) => s + p.y, 0) / room.boundary.length;
        items.push({
          key: `relay-${room.id}`,
          pos: [cx - 1.6, floor.elevationM, cz + 1.2],
          rot: 0
        });
      }
    }
    return items.slice(0, 4);
  }, [building.floors, building.rooms, visibleFloorIds]);

  return (
    <GlbErrorBoundary>
      <Suspense fallback={null}>
        <group name="static-glb-equipment">
          {/* Exterior emergency command apron props on ground level */}
          {groundVisible && (
            <>
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.firetruck}
                position={[fp.x + 8, 0, fp.y + fp.heightM + 5.2]}
                rotationY={Math.PI * 0.5}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.ambulance}
                position={[fp.x + fp.widthM - 9, 0, fp.y + fp.heightM + 5.5]}
                rotationY={-Math.PI * 0.45}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.safety_cone}
                position={[fp.x + 13.5, 0, fp.y + fp.heightM + 3.2]}
              />
              <GlbInstance
                spec={STATIC_MODEL_MANIFEST.safety_cone}
                position={[fp.x + fp.widthM - 13.5, 0, fp.y + fp.heightM + 3.2]}
              />
            </>
          )}

          {/* Rooftop / top floor mechanical backup generator units */}
          {roofVisible && topFloor && (
            <GlbInstance
              spec={STATIC_MODEL_MANIFEST.generator}
              position={[fp.x + fp.widthM - 5.5, topFloor.elevationM, fp.y + 4.5]}
              rotationY={Math.PI * 0.5}
            />
          )}

          {/* Security command workstations & utility relay cabinets inside rooms */}
          {consolePlacements.map((c) => (
            <GlbInstance
              key={c.key}
              spec={STATIC_MODEL_MANIFEST.command_console}
              position={c.pos}
              rotationY={c.rot}
            />
          ))}
          {relayPlacements.map((r) => (
            <GlbInstance
              key={r.key}
              spec={STATIC_MODEL_MANIFEST.relay_panel}
              position={r.pos}
              rotationY={r.rot}
            />
          ))}
        </group>
      </Suspense>
    </GlbErrorBoundary>
  );
}
