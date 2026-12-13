import { useEffect, useMemo, useRef } from 'react';
import { useFrame, useThree } from '@react-three/fiber';
import { OrbitControls, OrthographicCamera, PerspectiveCamera } from '@react-three/drei';
import * as THREE from 'three';
import type { OrbitControls as OrbitControlsImpl } from 'three-stdlib';
import type {
  BuildingModel,
  CameraPreset,
  FireHazardCell,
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
  readonly fires: readonly FireHazardCell[];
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
  fires,
  firefighters,
  selectedFirefighterId,
  resetNonce
}: CameraRigProps) {
  const controlsRef = useRef<OrbitControlsImpl>(null);
  const { camera } = useThree();
  const isTransitioningRef = useRef(false);
  const userInteractingRef = useRef(false);

  const groundFp = building.floors[0]?.footprint ?? { x: 0, y: 0, widthM: 96, heightM: 56 };
  const centerX = groundFp.x + groundFp.widthM / 2;
  const centerZ = groundFp.y + groundFp.heightM / 2;

  const desired = useMemo(() => {
    const floor = building.floors.find((f) => f.id === selectedFloorId) ?? building.floors[0];
    const floorY = floor?.elevationM ?? 0;

    if (preset === 'Top') {
      return {
        pos: new THREE.Vector3(centerX, floorY + 92, centerZ + 0.01),
        target: new THREE.Vector3(centerX, floorY, centerZ)
      };
    }
    if (preset === 'Orthographic') {
      return {
        pos: new THREE.Vector3(centerX + 66, floorY + 48, centerZ + 58),
        target: new THREE.Vector3(centerX, floorY + 5, centerZ)
      };
    }
    if (preset === 'Perspective') {
      return {
        pos: new THREE.Vector3(-24, 30, centerZ + 44),
        target: new THREE.Vector3(centerX, 6, centerZ)
      };
    }
    if (preset === 'FloorIsolation') {
      return {
        pos: new THREE.Vector3(centerX + 54, floorY + 34, centerZ + 48),
        target: new THREE.Vector3(centerX, floorY, centerZ)
      };
    }
    if (preset === 'IncidentFocus') {
      const f = fires[0];
      if (f) {
        return {
          pos: new THREE.Vector3(f.position.x + 22, f.position.y + 16, f.position.z + 22),
          target: new THREE.Vector3(f.position.x, f.position.y + 1.5, f.position.z)
        };
      }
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
          pos: new THREE.Vector3(cx + 22, roomFloor + 16, cz + 22),
          target: new THREE.Vector3(cx, roomFloor + 1.5, cz)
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
          pos: new THREE.Vector3(cx + 20, roomFloor + 15, cz + 20),
          target: new THREE.Vector3(cx, roomFloor + 1.5, cz)
        };
      }
    }
    if (preset === 'AutoFollow') {
      const ff = firefighters.find((f) => f.id === selectedFirefighterId) ?? firefighters[0];
      if (ff) {
        return {
          pos: new THREE.Vector3(ff.position.x + 18, ff.position.y + 14, ff.position.z + 18),
          target: new THREE.Vector3(ff.position.x, ff.position.y + 1.2, ff.position.z)
        };
      }
    }
    // Wide Cinematic Isometric framing AMC-01 + bays + roads
    return {
      pos: new THREE.Vector3(centerX + 68, 48, centerZ + 58),
      target: new THREE.Vector3(centerX, 4.5, centerZ)
    };
  }, [
    preset,
    building,
    centerX,
    centerZ,
    selectedFloorId,
    selectedRoomId,
    selectedMissionId,
    missions,
    fires,
    firefighters,
    selectedFirefighterId
  ]);

  // Only start smooth camera flight when user explicitly changes preset / selection / reset — never on playback ticks
  useEffect(() => {
    userInteractingRef.current = false;
    if (preset === 'FreeOrbit') {
      isTransitioningRef.current = false;
      return;
    }
    isTransitioningRef.current = true;
  }, [
    preset,
    selectedFloorId,
    selectedRoomId,
    selectedMissionId,
    selectedFirefighterId,
    resetNonce
  ]);

  useFrame(({ clock }, delta) => {
    const controls = controlsRef.current;
    if (!controls) return;
    const alpha = 1 - Math.exp(-Math.min(delta, 0.1) * 5.0);

    // Operator mouse interaction immediately halts all automatic camera movements
    if (userInteractingRef.current) {
      if (camera.position.y < 1.2) camera.position.y = 1.2;
      return;
    }

    if (preset === 'DroneView') {
      const t = clock.elapsedTime * 0.16;
      const dronePos = new THREE.Vector3(
        centerX + Math.cos(t) * 66,
        36 + Math.sin(t * 0.6) * 8,
        centerZ + Math.sin(t) * 56
      );
      const droneTarget = new THREE.Vector3(centerX, 5, centerZ);
      camera.position.lerp(dronePos, alpha * 0.55);
      controls.target.lerp(droneTarget, alpha * 0.8);
      controls.update();
      return;
    }

    if (preset === 'InteriorWalkthrough') {
      const floor =
        building.floors.find((f) => f.id === selectedFloorId) ??
        building.floors[1] ??
        building.floors[0];
      const floorY = floor?.elevationM ?? 0;
      const walkX = centerX + Math.sin(clock.elapsedTime * 0.18) * 28;
      // Stay clear of Stair-B Central Core inside the 4.5m industrial spine corridor
      const spineZ = centerZ - 1.5;
      const eyePos = new THREE.Vector3(walkX, floorY + 2.3, spineZ);
      const lookTarget = new THREE.Vector3(
        walkX + (Math.cos(clock.elapsedTime * 0.18) >= 0 ? 14 : -14),
        floorY + 1.8,
        spineZ
      );
      camera.position.lerp(eyePos, alpha * 0.65);
      controls.target.lerp(lookTarget, alpha * 0.85);
      controls.update();
      return;
    }

    if (preset === 'GuidedTour') {
      const primaryFire = fires[0];
      const cx = primaryFire ? primaryFire.position.x * 0.4 + centerX * 0.6 : centerX;
      const cy = primaryFire ? primaryFire.position.y * 0.5 + 4.5 : 6;
      const cz = primaryFire ? primaryFire.position.z * 0.4 + centerZ * 0.6 : centerZ;
      const t = clock.elapsedTime * 0.2;
      const tourPos = new THREE.Vector3(
        cx + Math.cos(t) * 48,
        cy + 26 + Math.sin(t * 0.7) * 6,
        cz + Math.sin(t) * 42
      );
      camera.position.lerp(tourPos, alpha * 0.6);
      controls.target.lerp(new THREE.Vector3(cx, cy, cz), alpha * 0.8);
      controls.update();
      return;
    }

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
        camera.position.distanceTo(desired.pos) < 0.08 &&
        controls.target.distanceTo(desired.target) < 0.08
      ) {
        isTransitioningRef.current = false;
      }
    }

    if (camera.position.y < 1.2) {
      camera.position.y = 1.2;
    }
  });

  return (
    <>
      {preset === 'Orthographic' ? (
        <OrthographicCamera
          makeDefault
          position={[centerX + 66, 48, centerZ + 58]}
          zoom={9}
          near={0.1}
          far={450}
        />
      ) : (
        <PerspectiveCamera
          makeDefault
          position={[centerX + 68, 48, centerZ + 58]}
          fov={44}
          near={0.1}
          far={600}
        />
      )}
      <OrbitControls
        ref={controlsRef}
        enableDamping
        dampingFactor={0.045}
        rotateSpeed={0.78}
        panSpeed={0.85}
        zoomSpeed={0.95}
        maxPolarAngle={Math.PI * 0.49}
        minDistance={6}
        maxDistance={260}
        onStart={() => {
          userInteractingRef.current = true;
          isTransitioningRef.current = false;
        }}
      />
    </>
  );
}
