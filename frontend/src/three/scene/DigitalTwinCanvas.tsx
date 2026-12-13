import { Suspense, useEffect, useState } from 'react';
import { Canvas } from '@react-three/fiber';
import { useFpsMonitor } from '../../hooks/useFpsMonitor';
import { useSettingsStore } from '../../state/useSettingsStore';
import { useUiStore } from '../../state/useUiStore';
import type { DigitalTwinSnapshot } from '../../types/snapshot';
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
  const cameraResetNonce = useUiStore((s) => s.cameraResetNonce);
  const layers = useUiStore((s) => s.layers);

  const selectFloor = useUiStore((s) => s.selectFloor);
  const selectRoom = useUiStore((s) => s.selectRoom);
  const selectFirefighter = useUiStore((s) => s.selectFirefighter);
  const setCameraPreset = useUiStore((s) => s.setCameraPreset);
  const setFloorIsolationOnly = useUiStore((s) => s.setFloorIsolationOnly);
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
      className="flex h-full min-h-[360px] flex-col overflow-hidden rounded border border-fv-border bg-fv-panel"
    >
      <SceneControlsBar
        floors={snapshot.building.floors}
        selectedFloorId={selectedFloorId}
        cameraPreset={cameraPreset}
        floorIsolationOnly={floorIsolationOnly}
        layers={layers}
        onSelectFloor={selectFloor}
        onSetPreset={setCameraPreset}
        onToggleIsolation={() => setFloorIsolationOnly(!floorIsolationOnly)}
        onResetCamera={triggerCameraReset}
        onToggleLayer={toggleLayer}
      />

      <div className="relative flex-1 bg-[#080b10]">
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
              aria-label={`3D view of ${snapshot.building.name} at tick ${snapshot.tick}`}
            >
              <color attach="background" args={['#080b10']} />
              <fog attach="fog" args={['#080b10', 60, 175]} />
              <ambientLight intensity={0.65} />
              <directionalLight position={[40, 60, 35]} intensity={1.15} castShadow />
              <hemisphereLight args={['#a9c4e8', '#151b24', 0.45]} />

              <CameraRig
                preset={cameraPreset}
                building={snapshot.building}
                selectedFloorId={selectedFloorId}
                selectedRoomId={selectedRoomId}
                firefighters={snapshot.firefighters}
                selectedFirefighterId={selectedFirefighterId}
                resetNonce={cameraResetNonce}
              />

              <gridHelper args={[120, 30, '#1f2937', '#131a22']} position={[24, -0.25, 16]} />

              {layers.building && (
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
