import { useEffect, useMemo, useRef } from 'react';
import { useFrame, useThree } from '@react-three/fiber';
import { OrbitControls, OrthographicCamera, PerspectiveCamera } from '@react-three/drei';
import * as THREE from 'three';
import type { OrbitControls as OrbitControlsImpl } from 'three-stdlib';
import type {
  BuildingModel,
  CameraPreset,
  FirefighterState,
  MissionItem
} from '../../types/snapshot';

interface CameraRigProps {
  readonly preset: CameraPreset;
  readonly building: BuildingModel;
  readonly selectedFloorId: number;
  readonly selectedRoomId: number | null;
  readonly selectedMissionId: number | null;
  readonly missions: readonly MissionItem[];
  readonly firefighters: readonly FirefighterState[];
  readonly selectedFirefighterId: number | null;
  readonly resetNonce: number;
}

export function CameraRig({
  preset,
  building,
  selectedFloorId,
  selectedRoomId,
  selectedMissionId,
  missions,
  firefighters,
  selectedFirefighterId,
  resetNonce
}: CameraRigProps) {
  const controlsRef = useRef<OrbitControlsImpl>(null);
  const { camera } = useThree();
  const isTransitioningRef = useRef(false);

  const desired = useMemo(() => {
    const floor = building.floors.find((f) => f.id === selectedFloorId) ?? building.floors[0];
    const floorY = floor?.elevationM ?? 0;

    if (preset === 'Top') {
      return {
        pos: new THREE.Vector3(24, floorY + 56, 16.01),
        target: new THREE.Vector3(24, floorY, 16)
      };
    }
    if (preset === 'Orthographic') {
      return {
        pos: new THREE.Vector3(58, floorY + 34, 48),
        target: new THREE.Vector3(24, floorY + 4, 16)
      };
    }
    if (preset === 'Perspective') {
      return {
        pos: new THREE.Vector3(-12, 22, 48),
        target: new THREE.Vector3(24, 6, 16)
      };
    }
    if (preset === 'FloorIsolation') {
      return {
        pos: new THREE.Vector3(50, floorY + 24, 42),
        target: new THREE.Vector3(24, floorY, 16)
      };
    }
    if (preset === 'MissionFocus') {
      const m = missions.find((item) => item.id === selectedMissionId) ?? missions[0];
      const room = m
        ? (building.rooms.find((r) => r.id === m.roomId) ??
          building.rooms.find((r) => r.floorId === m.floorId))
        : undefined;
      if (room && room.boundary.length > 0) {
        const cx = room.boundary.reduce((s, p) => s + p.x, 0) / room.boundary.length;
        const cz = room.boundary.reduce((s, p) => s + p.y, 0) / room.boundary.length;
        const roomFloor = building.floors.find((f) => f.id === room.floorId)?.elevationM ?? floorY;
        return {
          pos: new THREE.Vector3(cx + 15, roomFloor + 11, cz + 15),
          target: new THREE.Vector3(cx, roomFloor + 1.2, cz)
        };
      }
    }
    if (preset === 'RoomFocus') {
      const room =
        building.rooms.find((r) => r.id === selectedRoomId) ??
        building.rooms.find((r) => r.floorId === selectedFloorId);
      if (room && room.boundary.length > 0) {
        const cx = room.boundary.reduce((s, p) => s + p.x, 0) / room.boundary.length;
        const cz = room.boundary.reduce((s, p) => s + p.y, 0) / room.boundary.length;
        const roomFloor = building.floors.find((f) => f.id === room.floorId)?.elevationM ?? floorY;
        return {
          pos: new THREE.Vector3(cx + 14, roomFloor + 12, cz + 14),
          target: new THREE.Vector3(cx, roomFloor + 1, cz)
        };
      }
    }
    if (preset === 'AutoFollow') {
      const ff = firefighters.find((f) => f.id === selectedFirefighterId) ?? firefighters[0];
      if (ff) {
        return {
          pos: new THREE.Vector3(ff.position.x + 12, ff.position.y + 10, ff.position.z + 12),
          target: new THREE.Vector3(ff.position.x, ff.position.y + 1, ff.position.z)
        };
      }
    }
    return {
      pos: new THREE.Vector3(56, 30, 48),
      target: new THREE.Vector3(24, 5, 16)
    };
  }, [
    preset,
    building,
    selectedFloorId,
    selectedRoomId,
    selectedMissionId,
    missions,
    firefighters,
    selectedFirefighterId
  ]);

  useEffect(() => {
    if (preset === 'FreeOrbit') {
      isTransitioningRef.current = false;
      return;
    }
    isTransitioningRef.current = true;
  }, [preset, desired, resetNonce]);

  useFrame((_, delta) => {
    const controls = controlsRef.current;
    if (!controls) return;
    // Smooth exponential ease-out decay independent of frame rate
    const alpha = 1 - Math.exp(-Math.min(delta, 0.1) * 5.8);

    if (preset === 'AutoFollow') {
      camera.position.lerp(desired.pos, alpha * 0.72);
      controls.target.lerp(desired.target, alpha);
      controls.update();
      return;
    }

    if (isTransitioningRef.current && preset !== 'FreeOrbit') {
      camera.position.lerp(desired.pos, alpha);
      controls.target.lerp(desired.target, alpha);
      controls.update();
      if (
        camera.position.distanceTo(desired.pos) < 0.06 &&
        controls.target.distanceTo(desired.target) < 0.06
      ) {
        isTransitioningRef.current = false;
      }
    }
  });

  return (
    <>
      {preset === 'Orthographic' ? (
        <OrthographicCamera makeDefault position={[58, 38, 48]} zoom={14} near={0.1} far={300} />
      ) : (
        <PerspectiveCamera makeDefault position={[56, 30, 48]} fov={44} near={0.1} far={400} />
      )}
      <OrbitControls
        ref={controlsRef}
        enableDamping
        dampingFactor={0.055}
        rotateSpeed={0.78}
        panSpeed={0.85}
        zoomSpeed={0.92}
        maxPolarAngle={Math.PI * 0.49}
        minDistance={6}
        maxDistance={160}
      />
    </>
  );
}
