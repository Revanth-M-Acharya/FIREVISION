import { useEffect, useMemo, useRef } from 'react';
import { useFrame, useThree } from '@react-three/fiber';
import { OrbitControls, OrthographicCamera, PerspectiveCamera } from '@react-three/drei';
import * as THREE from 'three';
import type { OrbitControls as OrbitControlsImpl } from 'three-stdlib';
import { getScenarioById } from '../../director/ScenarioCatalog';
import { evaluateDirectedCameraShot } from '../../director/ScenarioDirectorEngine';
import { evaluateStoryClock } from '../../director/StoryClock';
import { useScenarioDirectorStore } from '../../state/useScenarioDirectorStore';
import { evaluateVisualEventDirector } from '../effects/VisualEventDirector';
import { evaluateCameraChoreography } from './CameraDirector';
import type {
  BuildingModel,
  CameraPreset,
  FireHazardCell,
  FirefighterState,
  MissionItem
} from '../../types/snapshot';

interface CameraRigProps {
  readonly preset: CameraPreset;
  readonly tick?: number;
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
  tick: _tick = 0,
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
  const scratchPos = useMemo(() => new THREE.Vector3(), []);
  const scratchTarget = useMemo(() => new THREE.Vector3(), []);

  const groundFp = building.floors[0]?.footprint ?? { x: 0, y: 0, widthM: 140, heightM: 84 };
  const centerX = groundFp.x + groundFp.widthM / 2;
  const centerZ = groundFp.y + groundFp.heightM / 2;

  const desired = useMemo(() => {
    const floor = building.floors.find((f) => f.id === selectedFloorId) ?? building.floors[0];
    const floorY = floor?.elevationM ?? 0;

    if (preset === 'Top') {
      return {
        pos: new THREE.Vector3(centerX, floorY + 138, centerZ + 0.01),
        target: new THREE.Vector3(centerX, floorY, centerZ)
      };
    }
    if (preset === 'Orthographic') {
      return {
        pos: new THREE.Vector3(centerX + 88, floorY + 64, centerZ + 84),
        target: new THREE.Vector3(centerX, floorY + 6, centerZ)
      };
    }
    if (preset === 'Perspective') {
      return {
        pos: new THREE.Vector3(-36, 42, centerZ + 62),
        target: new THREE.Vector3(centerX, 7, centerZ)
      };
    }
    if (preset === 'FloorIsolation') {
      return {
        pos: new THREE.Vector3(centerX + 82, floorY + 46, centerZ + 74),
        target: new THREE.Vector3(centerX, floorY + 2, centerZ)
      };
    }
    if (preset === 'VehicleFollow') {
      const vx = groundFp.x + 24;
      const vz = groundFp.y + groundFp.heightM + 8.5;
      return {
        pos: new THREE.Vector3(vx + 20, 11, vz + 19),
        target: new THREE.Vector3(vx, 2.0, vz)
      };
    }
    if (preset === 'IncidentFocus') {
      const f = fires[0];
      if (f) {
        return {
          pos: new THREE.Vector3(f.position.x + 26, f.position.y + 18, f.position.z + 26),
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
          pos: new THREE.Vector3(cx + 26, roomFloor + 18, cz + 26),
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
          pos: new THREE.Vector3(cx + 24, roomFloor + 17, cz + 24),
          target: new THREE.Vector3(cx, roomFloor + 1.5, cz)
        };
      }
    }
    if (preset === 'AutoFollow') {
      const ff = firefighters.find((f) => f.id === selectedFirefighterId) ?? firefighters[0];
      if (ff) {
        return {
          pos: new THREE.Vector3(ff.position.x + 22, ff.position.y + 15, ff.position.z + 22),
          target: new THREE.Vector3(ff.position.x, ff.position.y + 1.2, ff.position.z)
        };
      }
    }
    // Wide Cinematic Isometric framing 140m x 84m AMC-01 + staging bays + campus yard
    return {
      pos: new THREE.Vector3(centerX + 114, 80, centerZ + 112),
      target: new THREE.Vector3(centerX, 6, centerZ)
    };
  }, [
    preset,
    building,
    groundFp.heightM,
    groundFp.x,
    groundFp.y,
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
    if (preset === 'FreeOrbit' || preset === 'FreeFly') {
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
    const alpha = 1 - Math.exp(-Math.min(delta, 0.05) * 4.4);

    // Operator mouse interaction immediately halts all automatic camera movements
    if (userInteractingRef.current) {
      if (camera.position.y < 1.5) camera.position.y = 1.5;
      return;
    }

    if (preset === 'DroneView') {
      const t = clock.elapsedTime * 0.14;
      scratchPos.set(
        centerX + Math.cos(t) * 112,
        58 + Math.sin(t * 0.6) * 8,
        centerZ + Math.sin(t) * 98
      );
      scratchTarget.set(centerX, 6, centerZ);
      camera.position.lerp(scratchPos, alpha * 0.55);
      controls.target.lerp(scratchTarget, alpha * 0.8);
      controls.update();
      return;
    }

    if (preset === 'InteriorWalkthrough') {
      const floor =
        building.floors.find((f) => f.id === selectedFloorId) ??
        building.floors[1] ??
        building.floors[0];
      const floorY = floor?.elevationM ?? 0;
      const walkX = centerX + Math.sin(clock.elapsedTime * 0.14) * 40;
      // Unobstructed spine aisle at z = 36.2 between northern rooms (z=34) and stairwell/lift core (z=38.9)
      const spineZ = groundFp.y + 36.2;
      scratchPos.set(walkX, floorY + 2.5, spineZ);
      scratchTarget.set(
        walkX + (Math.cos(clock.elapsedTime * 0.14) >= 0 ? 22 : -22),
        floorY + 2.0,
        spineZ
      );
      camera.position.lerp(scratchPos, alpha * 0.85);
      controls.target.lerp(scratchTarget, alpha * 0.9);
      controls.update();
      return;
    }

    if (preset === 'GuidedTour') {
      const dir = useScenarioDirectorStore.getState();
      const scenario = getScenarioById(dir.scenarioId);
      const chapter = scenario.chapters[dir.chapterIndex] ?? scenario.chapters[0]!;
      const clockFrame = evaluateStoryClock(chapter, dir.chapterIndex, dir.chapterProgress);
      const shot = evaluateDirectedCameraShot(chapter, clockFrame.cameraProgress);
      const visualEvent = evaluateVisualEventDirector(
        dir.scenarioId,
        dir.chapterIndex,
        dir.chapterProgress,
        {
          fires,
          occupants: [],
          smoke: [],
          heatCells: [],
          gasClouds: [],
          sensors: [],
          firefighters,
          missions,
          routes: [],
          timeline: [],
          tick: clockFrame.continuousTick,
          timestampMs: 0,
          feedAgeMs: 0,
          feedStatus: 'Nominal',
          building,
          versions: { snapshotVersion: 1, buildingVersion: 1 }
        } as never
      );
      const choreography = evaluateCameraChoreography(
        clock.elapsedTime,
        shot.shotType,
        shot.dampingWeight,
        visualEvent
      );
      scratchPos.set(
        shot.position[0] + choreography.offset[0],
        shot.position[1] + choreography.offset[1],
        shot.position[2] + choreography.offset[2]
      );
      scratchTarget.set(shot.target[0], shot.target[1], shot.target[2]);
      camera.position.lerp(scratchPos, alpha * choreography.dampingFactor);
      controls.target.lerp(scratchTarget, alpha * (choreography.dampingFactor + 0.1));
      controls.update();
      return;
    }

    if (preset === 'AutoFollow') {
      camera.position.lerp(desired.pos, alpha * 0.72);
      controls.target.lerp(desired.target, alpha);
      controls.update();
      return;
    }

    if (isTransitioningRef.current && preset !== 'FreeOrbit' && preset !== 'FreeFly') {
      camera.position.lerp(desired.pos, alpha * 0.85);
      controls.target.lerp(desired.target, alpha * 0.95);
      controls.update();
      if (
        camera.position.distanceTo(desired.pos) < 0.08 &&
        controls.target.distanceTo(desired.target) < 0.08
      ) {
        isTransitioningRef.current = false;
      }
    }

    if (camera.position.y < 1.5) {
      camera.position.y = 1.5;
    }
  });

  return (
    <>
      {preset === 'Orthographic' ? (
        <OrthographicCamera
          makeDefault
          position={[centerX + 88, 64, centerZ + 84]}
          zoom={6.5}
          near={0.1}
          far={600}
        />
      ) : (
        <PerspectiveCamera
          makeDefault
          position={[centerX + 114, 80, centerZ + 112]}
          fov={44}
          near={0.1}
          far={850}
        />
      )}
      <OrbitControls
        ref={controlsRef}
        enableDamping
        dampingFactor={0.045}
        rotateSpeed={0.78}
        panSpeed={preset === 'FreeFly' ? 1.15 : 0.9}
        zoomSpeed={0.95}
        maxPolarAngle={preset === 'FreeFly' ? Math.PI * 0.495 : Math.PI * 0.488}
        minDistance={6}
        maxDistance={360}
        onStart={() => {
          userInteractingRef.current = true;
          isTransitioningRef.current = false;
        }}
      />
    </>
  );
}
