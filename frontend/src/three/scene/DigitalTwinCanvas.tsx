import { Suspense, useEffect, useState } from 'react';
import { ContactShadows, Environment, Lightformer } from '@react-three/drei';
import { Canvas } from '@react-three/fiber';
import * as THREE from 'three';
import { useFpsMonitor } from '../../hooks/useFpsMonitor';
import { useSettingsStore } from '../../state/useSettingsStore';
import { useUiStore } from '../../state/useUiStore';
import type { DigitalTwinSnapshot } from '../../types/snapshot';
import { FacilityEnvironment } from '../building/FacilityEnvironment';
import { ProceduralBuilding } from '../building/ProceduralBuilding';
import { CameraRig } from '../camera/CameraRig';
import { SceneControlsBar } from '../controls/SceneControlsBar';
import { ProceduralHeatMap } from '../effects/ProceduralHeatMap';
import { ViewportOverlay } from '../overlays/ViewportOverlay';
import { ProceduralHazards } from '../particles/ProceduralHazards';
import { ProceduralFirefighters } from '../renderers/ProceduralFirefighters';
import { ProceduralOccupants } from '../renderers/ProceduralOccupants';
import { ProceduralRoutes } from '../renderers/ProceduralRoutes';
import { ProceduralSensors } from '../renderers/ProceduralSensors';
import { StaticPropModels } from '../renderers/StaticPropModels';

function isWebGlAvailable(): boolean {
  try {
    const canvas = document.createElement('canvas');
    return Boolean(
      typeof window !== 'undefined' && (canvas.getContext('webgl2') ?? canvas.getContext('webgl'))
    );
  } catch {
    return false;
  }
}

interface DigitalTwinCanvasProps {
  readonly snapshot: DigitalTwinSnapshot;
}

export function DigitalTwinCanvas({ snapshot }: DigitalTwinCanvasProps) {
  const selectedFloorId = useUiStore((s) => s.selectedFloorId);
  const selectedRoomId = useUiStore((s) => s.selectedRoomId);
  const selectedMissionId = useUiStore((s) => s.selectedMissionId);
  const selectedFirefighterId = useUiStore((s) => s.selectedFirefighterId);
  const cameraPreset = useUiStore((s) => s.cameraPreset);
  const floorIsolationOnly = useUiStore((s) => s.floorIsolationOnly);
  const floorPlanOpen = useUiStore((s) => s.floorPlanOpen);
  const cameraResetNonce = useUiStore((s) => s.cameraResetNonce);
  const layers = useUiStore((s) => s.layers);

  const selectFloor = useUiStore((s) => s.selectFloor);
  const selectRoom = useUiStore((s) => s.selectRoom);
  const selectFirefighter = useUiStore((s) => s.selectFirefighter);
  const setCameraPreset = useUiStore((s) => s.setCameraPreset);
  const setFloorIsolationOnly = useUiStore((s) => s.setFloorIsolationOnly);
  const toggleFloorPlanOpen = useUiStore((s) => s.toggleFloorPlanOpen);
  const triggerCameraReset = useUiStore((s) => s.triggerCameraReset);
  const toggleLayer = useUiStore((s) => s.toggleLayer);

  const developerMode = useSettingsStore((s) => s.developerMode);
  const reducedMotion = useSettingsStore((s) => s.reducedMotion);

  const [effectsPaused, setEffectsPaused] = useState(false);
  const [hasWebGl, setHasWebGl] = useState(false);

  useEffect(() => {
    setHasWebGl(isWebGlAvailable());
  }, []);

  const fps = useFpsMonitor(developerMode);
  const animateEffects = !reducedMotion && !effectsPaused;

  return (
    <section
      aria-label="3D Procedural Digital Twin Viewport"
      className="flex h-full min-h-[460px] flex-col overflow-hidden rounded-lg border border-fv-border bg-fv-panel shadow-fv-elevated"
    >
      <SceneControlsBar
        floors={snapshot.building.floors}
        selectedFloorId={selectedFloorId}
        cameraPreset={cameraPreset}
        floorIsolationOnly={floorIsolationOnly}
        floorPlanOpen={floorPlanOpen}
        layers={layers}
        onSelectFloor={selectFloor}
        onSetPreset={setCameraPreset}
        onToggleIsolation={() => setFloorIsolationOnly(!floorIsolationOnly)}
        onToggleFloorPlan={toggleFloorPlanOpen}
        onResetCamera={triggerCameraReset}
        onToggleLayer={toggleLayer}
      />

      <div className="relative flex-1 bg-[#07080a]">
        {hasWebGl ? (
          <Suspense
            fallback={
              <div className="flex h-full items-center justify-center text-xs text-fv-muted">
                Initializing Three.js procedural scene…
              </div>
            }
          >
            <Canvas
              shadows
              dpr={[1, 2]}
              gl={{
                antialias: true,
                powerPreference: 'high-performance',
                toneMapping: THREE.ACESFilmicToneMapping,
                toneMappingExposure: 1.08
              }}
              aria-label={`3D view of ${snapshot.building.name} at tick ${snapshot.tick}`}
            >
              <color attach="background" args={['#07080a']} />
              <fogExp2 attach="fog" args={['#07080a', 0.0042]} />

              {/* Calibrated emergency command studio + fire rim lighting */}
              <ambientLight intensity={0.62} />
              <directionalLight
                position={[44, 62, 36]}
                intensity={1.45}
                color="#fff3e6"
                castShadow
                shadow-mapSize={[2048, 2048]}
                shadow-bias={-0.0004}
                shadow-camera-left={-45}
                shadow-camera-right={45}
                shadow-camera-top={45}
                shadow-camera-bottom={-45}
              />
              <directionalLight position={[-32, 24, -24]} intensity={0.55} color="#b91c1c" />
              <hemisphereLight args={['#d8e0ec', '#161a22', 0.78]} />

              {/* Procedural PBR studio reflections (zero external HDR fetch) */}
              <Environment resolution={256} frames={1}>
                <Lightformer
                  form="rect"
                  intensity={1.7}
                  color="#f5f5f5"
                  position={[24, 30, 16]}
                  rotation={[Math.PI / 2, 0, 0]}
                  scale={[50, 40, 1]}
                />
                <Lightformer
                  form="rect"
                  intensity={0.9}
                  color="#ea580c"
                  position={[-20, 14, 32]}
                  rotation={[0, Math.PI / 4, 0]}
                  scale={[20, 8, 1]}
                />
                <Lightformer
                  form="rect"
                  intensity={0.7}
                  color="#94a3b8"
                  position={[60, 18, -10]}
                  rotation={[0, -Math.PI / 3, 0]}
                  scale={[22, 10, 1]}
                />
              </Environment>

              <CameraRig
                preset={cameraPreset}
                building={snapshot.building}
                selectedFloorId={selectedFloorId}
                selectedRoomId={selectedRoomId}
                selectedMissionId={selectedMissionId}
                missions={snapshot.missions}
                fires={snapshot.fires}
                firefighters={snapshot.firefighters}
                selectedFirefighterId={selectedFirefighterId}
                resetNonce={cameraResetNonce}
              />

              <FacilityEnvironment building={snapshot.building} />
              <ContactShadows
                position={[24, -0.17, 16]}
                opacity={0.45}
                scale={98}
                blur={1.8}
                far={14}
              />

              {layers.building && (
                <>
                  <ProceduralBuilding
                    building={snapshot.building}
                    selectedFloorId={selectedFloorId}
                    selectedRoomId={selectedRoomId}
                    floorIsolationOnly={floorIsolationOnly}
                    showZones={layers.zones}
                    onSelectFloor={selectFloor}
                    onSelectRoom={(roomId, floorId) => {
                      selectFloor(floorId);
                      selectRoom(roomId);
                    }}
                  />
                  <StaticPropModels
                    building={snapshot.building}
                    selectedFloorId={selectedFloorId}
                    floorIsolationOnly={floorIsolationOnly}
                    animated={animateEffects}
                  />
                </>
              )}

              {layers.heatMap && (
                <ProceduralHeatMap
                  heatCells={snapshot.heatCells}
                  selectedFloorId={selectedFloorId}
                  floorIsolationOnly={floorIsolationOnly}
                  animated={animateEffects}
                />
              )}

              <ProceduralHazards
                fires={snapshot.fires}
                smoke={snapshot.smoke}
                gasClouds={snapshot.gasClouds}
                showFire={layers.fire}
                showSmoke={layers.smoke}
                showGas={layers.gas}
                selectedFloorId={selectedFloorId}
                floorIsolationOnly={floorIsolationOnly}
                animated={animateEffects}
              />

              {layers.occupants && (
                <ProceduralOccupants
                  occupants={snapshot.occupants}
                  selectedFloorId={selectedFloorId}
                  floorIsolationOnly={floorIsolationOnly}
                />
              )}

              {layers.firefighters && (
                <ProceduralFirefighters
                  firefighters={snapshot.firefighters}
                  selectedFloorId={selectedFloorId}
                  selectedFirefighterId={selectedFirefighterId}
                  floorIsolationOnly={floorIsolationOnly}
                  animated={animateEffects}
                  onSelectFirefighter={selectFirefighter}
                />
              )}

              {layers.sensors && (
                <ProceduralSensors
                  sensors={snapshot.sensors}
                  selectedFloorId={selectedFloorId}
                  floorIsolationOnly={floorIsolationOnly}
                />
              )}

              {layers.routes && (
                <ProceduralRoutes
                  routes={snapshot.routes}
                  selectedMissionId={selectedMissionId}
                  selectedFloorId={selectedFloorId}
                  floorIsolationOnly={floorIsolationOnly}
                  animated={animateEffects}
                />
              )}
            </Canvas>
          </Suspense>
        ) : (
          <div className="flex h-full flex-col justify-center p-4 text-xs text-fv-muted">
            <p className="font-semibold text-fv-text">
              3D Procedural Digital Twin (WebGL inactive in current environment — showing structured
              telemetry)
            </p>
            <p className="mt-1">
              Floors: {snapshot.building.floors.length} • Rooms: {snapshot.building.rooms.length} •
              Fires: {snapshot.fires.length} • Victims: {snapshot.occupants.length} • Responders:{' '}
              {snapshot.firefighters.length} • Routes: {snapshot.routes.length}
            </p>
          </div>
        )}

        <ViewportOverlay
          snapshot={snapshot}
          developerMode={developerMode}
          fps={fps}
          animationPaused={!animateEffects}
          onToggleAnimation={() => setEffectsPaused((p) => !p)}
        />
      </div>
    </section>
  );
}
