import { memo, useCallback, useMemo, Suspense, useEffect, useRef, useState } from 'react';
import { ContactShadows, Environment, Lightformer } from '@react-three/drei';
import { Canvas } from '@react-three/fiber';
import * as THREE from 'three';
import {
  DeveloperPerfMonitor,
  ThreeSceneStatsProbe
} from '../../components/dev/DeveloperPerfMonitor';
import { useFpsMonitor } from '../../hooks/useFpsMonitor';
import { computeBaselineFactoryState } from '../../simulation/BaselineFactoryLifeEngine';
import { computeDynamicBuildingFireState } from '../../simulation/DynamicBuildingFireEngine';
import { computeHumanBehaviorState } from '../../simulation/HumanBehaviorEngine';
import { computeMultiAgentResponseState } from '../../simulation/MultiAgentResponseEngine';
import { computeMultiStageDetectionState } from '../../simulation/MultiStageDetectionEngine';
import { computeRecoveryState } from '../../simulation/RecoveryEngine';
import { computeRescueOperationsState } from '../../simulation/RescueOperationsEngine';
import { getScenarioById } from '../../director/ScenarioCatalog';
import { evaluateStoryClock } from '../../director/StoryClock';
import { DynamicBuildingSystems } from '../effects/DynamicBuildingSystems';
import { evaluateDynamicLighting } from '../effects/DynamicLightingDirector';
import { evaluateVisualEventDirector } from '../effects/VisualEventDirector';
import { useScenarioDirectorStore } from '../../state/useScenarioDirectorStore';
import { useSettingsStore } from '../../state/useSettingsStore';
import { useUiStore } from '../../state/useUiStore';
import type { DigitalTwinSnapshot } from '../../types/snapshot';
import { FacilityEnvironment } from '../building/FacilityEnvironment';
import { ProceduralBuilding } from '../building/ProceduralBuilding';
import { ProductionCells } from '../building/ProductionCells';
import { CameraRig } from '../camera/CameraRig';
import { ScenarioDirectorDriver } from '../camera/ScenarioDirectorDriver';
import { SceneControlsBar } from '../controls/SceneControlsBar';
import { ProceduralHeatMap } from '../effects/ProceduralHeatMap';
import { ViewportOverlay } from '../overlays/ViewportOverlay';
import { WorldEventCallouts } from '../overlays/WorldEventCallouts';
import { ChapterCinemaOverlays } from '../../widgets/ChapterCinemaOverlays';
import { ProceduralHazards } from '../particles/ProceduralHazards';
import { ProceduralFirefighters } from '../renderers/ProceduralFirefighters';
import { ProceduralFactoryActors } from '../renderers/ProceduralFactoryActors';
import { ProceduralMultiAgents } from '../renderers/ProceduralMultiAgents';
import { ProceduralOccupants } from '../renderers/ProceduralOccupants';
import { ProceduralRoutes } from '../renderers/ProceduralRoutes';
import { ProceduralSensors } from '../renderers/ProceduralSensors';
import { StaticPropModels } from '../renderers/StaticPropModels';
import { ScenarioDirectorBar } from '../../widgets/ScenarioDirectorBar';
import { StoryNarratorBox } from '../../widgets/StoryNarratorBox';

const IS_DEV = Boolean((import.meta as unknown as { env?: { DEV?: boolean } }).env?.DEV);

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

export const DigitalTwinCanvas = memo(function DigitalTwinCanvas({
  snapshot
}: DigitalTwinCanvasProps) {
  const selectedFloorId = useUiStore((s) => s.selectedFloorId);
  const selectedRoomId = useUiStore((s) => s.selectedRoomId);
  const selectedMissionId = useUiStore((s) => s.selectedMissionId);
  const selectedFirefighterId = useUiStore((s) => s.selectedFirefighterId);
  const cameraPreset = useUiStore((s) => s.cameraPreset);
  const floorIsolationOnly = useUiStore((s) => s.floorIsolationOnly);
  const floorPlanOpen = useUiStore((s) => s.floorPlanOpen);
  const modelViewMode = useUiStore((s) => s.modelViewMode);
  const hoveredObject = useUiStore((s) => s.hoveredObject);
  const cameraResetNonce = useUiStore((s) => s.cameraResetNonce);
  const layers = useUiStore((s) => s.layers);

  const selectFloor = useUiStore((s) => s.selectFloor);
  const selectRoom = useUiStore((s) => s.selectRoom);
  const selectFirefighter = useUiStore((s) => s.selectFirefighter);
  const setCameraPreset = useUiStore((s) => s.setCameraPreset);
  const setFloorIsolationOnly = useUiStore((s) => s.setFloorIsolationOnly);
  const toggleFloorPlanOpen = useUiStore((s) => s.toggleFloorPlanOpen);
  const toggleModelViewMode = useUiStore((s) => s.toggleModelViewMode);
  const setModelViewMode = useUiStore((s) => s.setModelViewMode);
  const triggerCameraReset = useUiStore((s) => s.triggerCameraReset);
  const toggleLayer = useUiStore((s) => s.toggleLayer);

  const developerMode = useSettingsStore((s) => s.developerMode);
  const reducedMotion = useSettingsStore((s) => s.reducedMotion);
  const dirEnabled = useScenarioDirectorStore((s) => s.enabled);
  const dirPlaying = useScenarioDirectorStore((s) => s.playing);
  const dirScenarioId = useScenarioDirectorStore((s) => s.scenarioId);
  const dirChapterIndex = useScenarioDirectorStore((s) => s.chapterIndex);
  const dirChapterProgress = useScenarioDirectorStore((s) => s.chapterProgress);
  const continuousTick = useMemo(() => {
    if (!dirEnabled || !dirPlaying) return snapshot.tick;
    const sc = getScenarioById(dirScenarioId);
    const ch = sc.chapters[dirChapterIndex] ?? sc.chapters[0]!;
    return evaluateStoryClock(ch, dirChapterIndex, dirChapterProgress).continuousTick;
  }, [dirEnabled, dirPlaying, dirScenarioId, dirChapterIndex, dirChapterProgress, snapshot.tick]);

  const [effectsPaused, setEffectsPaused] = useState(false);
  const [hasWebGl, setHasWebGl] = useState(false);
  const [osReducedMotion, setOsReducedMotion] = useState(false);
  const tooltipRef = useRef<HTMLDivElement>(null);

  useEffect(() => {
    setHasWebGl(isWebGlAvailable());
    const mq = window.matchMedia?.('(prefers-reduced-motion: reduce)');
    if (!mq) return undefined;
    setOsReducedMotion(mq.matches);
    const onChange = (e: MediaQueryListEvent) => setOsReducedMotion(e.matches);
    mq.addEventListener?.('change', onChange);
    return () => mq.removeEventListener?.('change', onChange);
  }, []);

  const animateEffects = !reducedMotion && !osReducedMotion && !effectsPaused;
  const fps = useFpsMonitor(developerMode || animateEffects);
  const lodTier = fps >= 48 ? 'high' : fps >= 28 ? 'medium' : 'low';
  const renderCountRef = useRef(0);
  renderCountRef.current += 1;
  const [threeStats, setThreeStats] = useState<{ count: number; renderMs: number }>({
    count: 0,
    renderMs: 0
  });
  const handleThreeStatsSample = useCallback((count: number, renderMs: number) => {
    setThreeStats((prev) =>
      prev.count === count && prev.renderMs === renderMs ? prev : { count, renderMs }
    );
  }, []);
  const factoryState = useMemo(
    () => computeBaselineFactoryState(snapshot.tick, snapshot.building),
    [snapshot.tick, snapshot.building]
  );
  const humanBehavior = useMemo(
    () => computeHumanBehaviorState(snapshot.tick, snapshot.building, factoryState),
    [snapshot.tick, snapshot.building, factoryState]
  );
  const detectionState = useMemo(() => computeMultiStageDetectionState(snapshot), [snapshot]);
  const dynamicBuilding = useMemo(() => computeDynamicBuildingFireState(snapshot), [snapshot]);
  const multiAgent = useMemo(() => computeMultiAgentResponseState(snapshot), [snapshot]);
  const rescueOps = useMemo(() => computeRescueOperationsState(snapshot), [snapshot]);
  const recovery = useMemo(() => computeRecoveryState(snapshot), [snapshot]);
  const visualEvent = useMemo(
    () => evaluateVisualEventDirector(dirScenarioId, dirChapterIndex, dirChapterProgress, snapshot),
    [dirScenarioId, dirChapterIndex, dirChapterProgress, snapshot]
  );
  const smokeAvgOpacity = useMemo(
    () =>
      snapshot.smoke.reduce((acc, s) => acc + s.opacity, 0) / Math.max(1, snapshot.smoke.length),
    [snapshot.smoke]
  );
  const dynamicLighting = useMemo(
    () =>
      evaluateDynamicLighting(
        dirScenarioId,
        dirChapterIndex,
        continuousTick,
        snapshot.fires.length,
        smokeAvgOpacity,
        visualEvent
      ),
    [
      dirScenarioId,
      dirChapterIndex,
      continuousTick,
      snapshot.fires.length,
      smokeAvgOpacity,
      visualEvent
    ]
  );

  return (
    <section
      aria-label="3D Procedural Digital Twin Viewport"
      className={
        modelViewMode
          ? 'fixed inset-0 z-50 flex h-screen w-screen flex-col overflow-hidden bg-[#07080a]'
          : 'flex h-full min-h-[460px] flex-col overflow-hidden rounded-lg border border-fv-border bg-fv-panel shadow-fv-elevated'
      }
    >
      {!modelViewMode && (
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
          onToggleModelView={toggleModelViewMode}
          onResetCamera={triggerCameraReset}
          onToggleLayer={toggleLayer}
        />
      )}

      <div
        className="relative flex-1 bg-[#07080a]"
        onPointerMove={(e) => {
          const el = tooltipRef.current;
          if (!el) return;
          const rect = e.currentTarget.getBoundingClientRect();
          const x = Math.min(
            Math.max(12, e.clientX - rect.left + 16),
            Math.max(12, rect.width - 260)
          );
          const y = Math.min(
            Math.max(12, e.clientY - rect.top + 16),
            Math.max(12, rect.height - 84)
          );
          el.style.transform = `translate3d(${x}px, ${y}px, 0)`;
        }}
      >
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
                toneMappingExposure: 1.18
              }}
              aria-label={`3D view of ${snapshot.building.name} at tick ${snapshot.tick}`}
            >
              <color attach="background" args={['#07080a']} />
              <fogExp2
                attach="fog"
                args={['#07080a', Math.min(0.0038, Math.max(0.0014, dynamicBuilding.fogDensity))]}
              />

              {/* Calibrated emergency command studio + fire rim lighting */}
              <ambientLight intensity={dynamicLighting.ambientIntensity} />
              <directionalLight
                position={[130, 140, 100]}
                intensity={dynamicLighting.keyLightIntensity}
                color="#fff3e6"
                castShadow
                shadow-mapSize={[2048, 2048]}
                shadow-bias={-0.00035}
                shadow-normalBias={0.02}
                shadow-camera-left={-130}
                shadow-camera-right={130}
                shadow-camera-top={130}
                shadow-camera-bottom={-130}
              />
              <directionalLight position={[-32, 32, -24]} intensity={0.68} color="#b91c1c" />
              <directionalLight position={[150, 48, 120]} intensity={0.42} color="#38bdf8" />
              <hemisphereLight args={['#d8e0ec', '#141820', 0.94]} />
              {snapshot.fires[0] && (
                <pointLight
                  position={[
                    snapshot.fires[0].position.x,
                    snapshot.fires[0].position.y + 2.6,
                    snapshot.fires[0].position.z
                  ]}
                  color="#fb923c"
                  intensity={Math.min(54, 18 + snapshot.fires[0].intensity * 32)}
                  distance={48}
                  decay={1.7}
                />
              )}

              {/* Procedural PBR studio reflections (zero external HDR fetch) */}
              <Environment resolution={256} frames={1}>
                <Lightformer
                  form="rect"
                  intensity={1.7}
                  color="#f5f5f5"
                  position={[70, 52, 42]}
                  rotation={[Math.PI / 2, 0, 0]}
                  scale={[160, 110, 1]}
                />
                <Lightformer
                  form="rect"
                  intensity={0.9}
                  color="#ea580c"
                  position={[-20, 18, 48]}
                  rotation={[0, Math.PI / 4, 0]}
                  scale={[36, 14, 1]}
                />
                <Lightformer
                  form="rect"
                  intensity={0.7}
                  color="#94a3b8"
                  position={[150, 26, -16]}
                  rotation={[0, -Math.PI / 3, 0]}
                  scale={[36, 14, 1]}
                />
              </Environment>

              <CameraRig
                preset={cameraPreset}
                tick={snapshot.tick}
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
              <ScenarioDirectorDriver />

              <FacilityEnvironment building={snapshot.building} />
              <ContactShadows
                position={[70, -0.135, 42]}
                opacity={0.42}
                scale={240}
                blur={2.1}
                far={24}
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
                  <ProductionCells
                    building={snapshot.building}
                    selectedFloorId={selectedFloorId}
                    floorIsolationOnly={floorIsolationOnly}
                    animated={animateEffects && !humanBehavior.summary.eStopConfirmed}
                  />
                  <StaticPropModels
                    building={snapshot.building}
                    tick={continuousTick}
                    selectedFloorId={selectedFloorId}
                    floorIsolationOnly={floorIsolationOnly}
                    animated={animateEffects}
                  />
                  <ProceduralFactoryActors
                    factoryState={humanBehavior.factoryState}
                    selectedFloorId={selectedFloorId}
                    floorIsolationOnly={floorIsolationOnly}
                    animated={animateEffects}
                  />
                  <DynamicBuildingSystems
                    state={dynamicBuilding}
                    selectedFloorId={selectedFloorId}
                    floorIsolationOnly={floorIsolationOnly}
                    animated={animateEffects}
                  />
                </>
              )}

              {layers.heatMap && (
                <ProceduralHeatMap
                  heatCells={recovery.effectiveHeatCells}
                  selectedFloorId={selectedFloorId}
                  floorIsolationOnly={floorIsolationOnly}
                  animated={animateEffects}
                />
              )}

              <ProceduralHazards
                fires={recovery.effectiveFires}
                smoke={snapshot.smoke}
                gasClouds={snapshot.gasClouds}
                tick={continuousTick}
                showFire={layers.fire}
                showSmoke={layers.smoke}
                showGas={layers.gas}
                selectedFloorId={selectedFloorId}
                floorIsolationOnly={floorIsolationOnly}
                animated={animateEffects}
                lodTier={lodTier}
              />
              {IS_DEV && developerMode && (
                <ThreeSceneStatsProbe enabled={true} onSample={handleThreeStatsSample} />
              )}

              {layers.occupants && (
                <ProceduralOccupants
                  occupants={rescueOps.effectiveOccupants}
                  selectedFloorId={selectedFloorId}
                  floorIsolationOnly={floorIsolationOnly}
                />
              )}

              {layers.firefighters && (
                <>
                  <ProceduralFirefighters
                    firefighters={multiAgent.coordinatedFirefighters}
                    selectedFloorId={selectedFloorId}
                    selectedFirefighterId={selectedFirefighterId}
                    floorIsolationOnly={floorIsolationOnly}
                    animated={animateEffects}
                    onSelectFirefighter={selectFirefighter}
                  />
                  <ProceduralMultiAgents
                    agents={multiAgent.supportAgents}
                    selectedFloorId={selectedFloorId}
                    floorIsolationOnly={floorIsolationOnly}
                    animated={animateEffects}
                  />
                </>
              )}

              {layers.sensors && (
                <ProceduralSensors
                  sensors={snapshot.sensors}
                  sensorReactions={detectionState.sensorReactions}
                  selectedFloorId={selectedFloorId}
                  floorIsolationOnly={floorIsolationOnly}
                />
              )}

              {layers.routes && (
                <ProceduralRoutes
                  routes={dynamicBuilding.effectiveRoutes}
                  selectedMissionId={selectedMissionId}
                  selectedFloorId={selectedFloorId}
                  floorIsolationOnly={floorIsolationOnly}
                  animated={animateEffects}
                />
              )}

              <WorldEventCallouts snapshot={snapshot} />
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

        {/* Chapter Intro & Ending Summary Cinematic Overlays */}
        <ChapterCinemaOverlays snapshot={snapshot} />

        {/* Pure Model View Exit Button — single floating control leaving fullscreen intact */}
        {modelViewMode && (
          <>
            <button
              type="button"
              onClick={() => setModelViewMode(false)}
              className="fv-glass fixed right-4 top-4 z-50 rounded-full px-4 py-1.5 text-xs font-semibold tracking-wide text-fv-text transition-colors hover:border-amber-400/50 hover:bg-[#141820]"
            >
              Exit Model View
            </button>
            <div className="fixed inset-x-4 bottom-4 z-40 flex flex-col gap-2">
              <StoryNarratorBox />
              <ScenarioDirectorBar />
            </div>
          </>
        )}

        {/* Cursor-Following Smooth 4-Field Hover Tooltip (hidden in Model View) */}
        {!modelViewMode && (
          <div
            ref={tooltipRef}
            role="status"
            aria-live="polite"
            className={`fv-glass pointer-events-none absolute left-0 top-0 z-30 w-64 px-3 py-2 text-xs transition-opacity duration-150 ${
              hoveredObject ? 'opacity-100' : 'opacity-0'
            }`}
          >
            {hoveredObject && (
              <>
                <div className="flex items-center justify-between gap-2">
                  <span className="text-[10px] font-semibold uppercase tracking-wider text-amber-400">
                    {hoveredObject.category}
                  </span>
                  <span className="rounded bg-white/10 px-1.5 py-0.5 font-mono text-[9px] font-medium text-fv-text">
                    {hoveredObject.status ?? 'Nominal'}
                  </span>
                </div>
                <div className="mt-1 font-semibold text-fv-text">{hoveredObject.label}</div>
                <div className="mt-0.5 font-mono text-[11px] leading-snug text-fv-muted">
                  {hoveredObject.detail}
                </div>
              </>
            )}
          </div>
        )}

        {!modelViewMode && (
          <ViewportOverlay
            snapshot={snapshot}
            factoryMetrics={humanBehavior.factoryState.metrics}
            humanSummary={humanBehavior.summary}
            detectionState={detectionState}
            dynamicBuilding={dynamicBuilding}
            recovery={recovery}
            developerMode={developerMode}
            fps={fps}
            animationPaused={!animateEffects}
            hoveredObject={null}
            onToggleAnimation={() => setEffectsPaused((p) => !p)}
          />
        )}
        {IS_DEV && developerMode && (
          <DeveloperPerfMonitor
            fps={fps}
            threeObjectCount={threeStats.count}
            renderTimeMs={threeStats.renderMs}
            reactRenderCount={renderCountRef.current}
          />
        )}
      </div>
    </section>
  );
});
