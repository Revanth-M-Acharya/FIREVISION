import { create } from 'zustand';
import type {
  BlackBoxBookmark,
  CameraPreset,
  CommandRecommendation,
  HoverObjectMetadata,
  LayerVisibility
} from '../types/snapshot';

export type MissionPanelTab = 'qnx' | 'queue' | 'details' | 'advisories' | 'timeline';

export interface OperatorAdvisoryAction {
  readonly recommendationId: number;
  readonly decision: CommandRecommendation['operatorDecision'];
  readonly reason: string;
  readonly operatorRole: string;
  readonly decidedAtMs: number;
}

interface UiState {
  selectedFloorId: number;
  selectedRoomId: number | null;
  selectedMissionId: number | null;
  selectedFirefighterId: number | null;
  cameraPreset: CameraPreset;
  floorIsolationOnly: boolean;
  cameraResetNonce: number;
  layers: LayerVisibility;
  replayMode: boolean;
  playing: boolean;
  currentTick: number;
  playbackRate: number;
  rightPanelTab: MissionPanelTab;
  bookmarks: readonly BlackBoxBookmark[];
  advisoryActions: Readonly<Record<number, OperatorAdvisoryAction>>;
  floorPlanOpen: boolean;
  floorPlanPinned: boolean;
  modelViewMode: boolean;
  isFullscreen: boolean;
  hoveredObject: HoverObjectMetadata | null;

  selectFloor: (floorId: number) => void;
  selectRoom: (roomId: number | null) => void;
  selectMission: (missionId: number | null) => void;
  selectFirefighter: (ffId: number | null) => void;
  setCameraPreset: (preset: CameraPreset) => void;
  setFloorIsolationOnly: (isolate: boolean) => void;
  triggerCameraReset: () => void;
  toggleLayer: (layer: keyof LayerVisibility) => void;
  setReplayMode: (enabled: boolean) => void;
  setPlaying: (playing: boolean) => void;
  setCurrentTick: (tick: number) => void;
  stepTick: (delta: number, maxTick: number) => void;
  setPlaybackRate: (rate: number) => void;
  setRightPanelTab: (tab: MissionPanelTab) => void;
  setFloorPlanOpen: (open: boolean) => void;
  toggleFloorPlanOpen: () => void;
  toggleFloorPlanPinned: () => void;
  setModelViewMode: (enabled: boolean) => void;
  toggleModelViewMode: () => void;
  setIsFullscreen: (fs: boolean) => void;
  setHoveredObject: (meta: HoverObjectMetadata | null) => void;
  addBookmark: (tick: number, label: string) => void;
  removeBookmark: (id: string) => void;
  recordAdvisoryDecision: (action: OperatorAdvisoryAction) => void;
}

const DEFAULT_LAYERS: LayerVisibility = {
  building: true,
  zones: true,
  fire: true,
  smoke: true,
  heatMap: true,
  gas: true,
  occupants: true,
  firefighters: true,
  sensors: true,
  routes: true
};

export const useUiStore = create<UiState>((set) => ({
  selectedFloorId: 2,
  selectedRoomId: 201,
  selectedMissionId: 1,
  selectedFirefighterId: 1,
  cameraPreset: 'Isometric',
  floorIsolationOnly: false,
  cameraResetNonce: 0,
  layers: DEFAULT_LAYERS,
  replayMode: false,
  playing: false,
  currentTick: 12,
  playbackRate: 1,
  rightPanelTab: 'qnx',
  bookmarks: [
    { id: 'bm-0', tick: 4, label: 'Room 201 untenable escalation', createdAtMs: 1765620004000 },
    { id: 'bm-1', tick: 12, label: 'E1-LEAD interior entry Stair-A', createdAtMs: 1765620012000 }
  ],
  advisoryActions: {},
  floorPlanOpen: false,
  floorPlanPinned: false,
  modelViewMode: false,
  isFullscreen: false,
  hoveredObject: null,

  selectFloor: (floorId) => set({ selectedFloorId: floorId }),
  selectRoom: (roomId) => set({ selectedRoomId: roomId }),
  selectMission: (missionId) => set({ selectedMissionId: missionId }),
  selectFirefighter: (ffId) => set({ selectedFirefighterId: ffId }),
  setCameraPreset: (preset) =>
    set({
      cameraPreset: preset,
      floorIsolationOnly: preset === 'FloorIsolation'
    }),
  setFloorIsolationOnly: (isolate) => set({ floorIsolationOnly: isolate }),
  triggerCameraReset: () =>
    set((s) => ({
      cameraPreset: 'Isometric',
      floorIsolationOnly: false,
      cameraResetNonce: s.cameraResetNonce + 1
    })),
  toggleLayer: (layer) =>
    set((s) => ({
      layers: {
        ...s.layers,
        [layer]: !s.layers[layer]
      }
    })),
  setReplayMode: (enabled) =>
    set({
      replayMode: enabled,
      playing: false
    }),
  setPlaying: (playing) => set({ playing }),
  setCurrentTick: (tick) => set({ currentTick: Math.max(0, tick) }),
  stepTick: (delta, maxTick) =>
    set((s) => ({
      currentTick: Math.max(0, Math.min(maxTick, s.currentTick + delta))
    })),
  setPlaybackRate: (rate) => set({ playbackRate: rate }),
  setRightPanelTab: (tab) => set({ rightPanelTab: tab }),
  setFloorPlanOpen: (open) => set({ floorPlanOpen: open }),
  toggleFloorPlanOpen: () => set((s) => ({ floorPlanOpen: !s.floorPlanOpen })),
  toggleFloorPlanPinned: () => set((s) => ({ floorPlanPinned: !s.floorPlanPinned })),
  setModelViewMode: (enabled) => set({ modelViewMode: enabled }),
  toggleModelViewMode: () => set((s) => ({ modelViewMode: !s.modelViewMode })),
  setIsFullscreen: (fs) => set({ isFullscreen: fs }),
  setHoveredObject: (meta) => set({ hoveredObject: meta }),
  addBookmark: (tick, label) =>
    set((s) => ({
      bookmarks: [
        ...s.bookmarks,
        {
          id: `bm-${Date.now()}-${s.bookmarks.length}`,
          tick,
          label: label.trim() || `Bookmark tick ${tick}`,
          createdAtMs: Date.now()
        }
      ]
    })),
  removeBookmark: (id) =>
    set((s) => ({
      bookmarks: s.bookmarks.filter((b) => b.id !== id)
    })),
  recordAdvisoryDecision: (action) =>
    set((s) => ({
      advisoryActions: {
        ...s.advisoryActions,
        [action.recommendationId]: action
      }
    }))
}));
