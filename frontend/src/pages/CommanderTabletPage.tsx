import { useCallback, useEffect, useMemo, useState } from 'react';
import { motion } from 'framer-motion';
import {
  Columns2,
  Maximize2,
  Pause,
  Play,
  RotateCcw,
  ShieldAlert,
  Volume2,
  VolumeX
} from 'lucide-react';
import { AudioDirector } from '../audio/AudioDirector';
import { useAudioSettingsStore } from '../audio/AudioSettingsStore';
import {
  type AudioCaptionState,
  classifyIncidentAudioSeverity,
  evaluateCommanderAudioEvents,
  MissionVoice,
  OPENING_SEQUENCE_CUES,
  RADIO_CHATTER_LIBRARY,
  resolveCameraDirectorAnnouncement,
  resolveRadioChatterIntervalMs
} from '../audio/MissionAudioCueEngine';
import { QnxArchitectureOverlay } from '../components/qnx/QnxArchitectureOverlay';
import { QnxSystemMonitorPanel } from '../components/qnx/QnxSystemMonitorPanel';
import { buildTabletTacticalData } from '../components/tablet/buildTabletTacticalData';
import { AfterActionReviewPanel } from '../components/tablet/aar/AfterActionReviewPanel';
import { evaluateAfterActionReview } from '../components/tablet/aar/MissionReportEngine';
import { MissionReportPreview } from '../components/tablet/aar/MissionReportPreview';
import { AdvisorPanel } from '../components/tablet/advisor/AdvisorPanel';
import { evaluateQnxAdvisorState } from '../components/tablet/advisor/QnxAdvisorEngine';
import { evaluateCommanderConsequences } from '../components/tablet/analytics/ConsequenceEngine';
import { MissionAnalyticsPanel } from '../components/tablet/analytics/MissionAnalyticsPanel';
import { evaluateCommanderDecisionEngine } from '../components/tablet/decisions/CommanderDecisionEngine';
import { DecisionCommandPanel } from '../components/tablet/decisions/DecisionCommandPanel';
import type { DecisionChoiceOption } from '../components/tablet/decisions/decisionTypes';
import {
  buildGuidedCheckpointPackage,
  buildMissionBriefingModel
} from '../components/tablet/gameplay/GuidedTacticalDirector';
import { MissionBriefingCard } from '../components/tablet/gameplay/MissionBriefingCard';
import { MissionCompleteOverlay } from '../components/tablet/gameplay/MissionCompleteOverlay';
import { TacticalIncidentOverlay } from '../components/tablet/gameplay/TacticalIncidentOverlay';
import { GlobalSearchBar, type GlobalSearchMatch } from '../components/tablet/GlobalSearchBar';
import { evaluateDynamicMissionState } from '../components/tablet/mission/MissionHistoryEngine';
import { ObjectivesPanel } from '../components/tablet/mission/ObjectivesPanel';
import { MiniBuildingNavigator } from '../components/tablet/MiniBuildingNavigator';
import { AssignmentsPanel } from '../components/tablet/operations/AssignmentsPanel';
import { MedicalOperationsPanel } from '../components/tablet/operations/MedicalOperationsPanel';
import { ResourcesPanel } from '../components/tablet/operations/ResourcesPanel';
import { CommunicationsPanel } from '../components/tablet/radio/CommunicationsPanel';
import { RadioNotificationStrip } from '../components/tablet/radio/RadioNotificationStrip';
import { SituationOverviewPanel } from '../components/tablet/SituationOverviewPanel';
import { type TabletCenterModule, TabletCommandDock } from '../components/tablet/TabletCommandDock';
import { TabletHeaderBar } from '../components/tablet/TabletHeaderBar';
import { TabletStatusBar } from '../components/tablet/TabletStatusBar';
import { QnxBootOverlay } from '../components/tablet/QnxBootOverlay';
import { playTabletUiCue } from '../components/tablet/tabletAudioCue';
import {
  deriveEmergencyLevel,
  deriveMissionLogEntries,
  deriveMissionStatus,
  deriveSystemHealthMetrics,
  type MissionLogEntry
} from '../components/tablet/tabletSyncSelectors';
import {
  buildTabletOperationsModel,
  type EmergencyResponder,
  type TeamUnitId
} from '../components/tablet/tabletTeamModels';
import { TacticalBuildingMap } from '../components/tablet/TacticalBuildingMap';
import { TeamsManagementPanel } from '../components/tablet/teams/TeamsManagementPanel';
import {
  deriveSynchronizedSnapshot,
  validateMissionSynchronization
} from '../director/MissionSyncEngine';
import { evaluateMissionRadioState } from '../director/radio/MissionRadioEngine';
import type {
  MissionRadioState,
  RadioChannelId,
  RadioTransmission
} from '../director/radio/radioTypes';
import { getScenarioById, SCENARIO_CATALOG } from '../director/ScenarioCatalog';
import { computeScenarioElapsedSeconds } from '../director/StoryClock';
import { useFpsMonitor } from '../hooks/useFpsMonitor';
import { computeDynamicBuildingFireState } from '../simulation/DynamicBuildingFireEngine';
import { computeQnxOrchestrationState } from '../simulation/QnxOrchestrationEngine';
import {
  type IssueCommandInput,
  useCommanderDecisionStore
} from '../state/useCommanderDecisionStore';
import { useGuidedGameplayStore } from '../state/useGuidedGameplayStore';
import { useScenarioDirectorStore } from '../state/useScenarioDirectorStore';
import { useUiStore } from '../state/useUiStore';
import { DigitalTwinCanvas } from '../three/scene/DigitalTwinCanvas';
import type { DigitalTwinSnapshot } from '../types/snapshot';
import { formatDurationSeconds } from '../utils/formatters';

interface CommanderTabletPageProps {
  readonly snapshot: DigitalTwinSnapshot;
}

function teamToChannel(team: TeamUnitId): RadioChannelId {
  if (team === 'HAZMAT TEAM') return 'HAZMAT';
  if (team === 'EMS TEAM') return 'EMS';
  return team;
}

export default function CommanderTabletPage({ snapshot }: CommanderTabletPageProps) {
  const scenarioId = useScenarioDirectorStore((s) => s.scenarioId);
  const chapterIndex = useScenarioDirectorStore((s) => s.chapterIndex);
  const chapterProgress = useScenarioDirectorStore((s) => s.chapterProgress);
  const playing = useScenarioDirectorStore((s) => s.playing);
  const speed = useScenarioDirectorStore((s) => s.speed);
  const resetNonce = useScenarioDirectorStore((s) => s.resetNonce);
  const acknowledgedRadioIds = useScenarioDirectorStore((s) => s.acknowledgedRadioIds);
  const readRadioIds = useScenarioDirectorStore((s) => s.readRadioIds);
  const setScenarioId = useScenarioDirectorStore((s) => s.setScenarioId);
  const setPlaying = useScenarioDirectorStore((s) => s.setPlaying);
  const setVoicePaused = useScenarioDirectorStore((s) => s.setVoicePaused);
  const restartScenario = useScenarioDirectorStore((s) => s.restartScenario);
  const acknowledgeRadioTransmission = useScenarioDirectorStore(
    (s) => s.acknowledgeRadioTransmission
  );
  const markRadioTransmissionRead = useScenarioDirectorStore((s) => s.markRadioTransmissionRead);

  const issuedCommands = useCommanderDecisionStore((s) => s.issuedCommands);
  const decidedCheckpoints = useCommanderDecisionStore((s) => s.decidedCheckpoints);
  const loggedExpiredCheckpoints = useCommanderDecisionStore((s) => s.loggedExpiredCheckpoints);
  const facilitySystems = useCommanderDecisionStore((s) => s.facilitySystems);
  const selectedMapTeam = useCommanderDecisionStore((s) => s.selectedMapTeam);
  const setSelectedMapTeam = useCommanderDecisionStore((s) => s.setSelectedMapTeam);
  const issueCommand = useCommanderDecisionStore((s) => s.issueCommand);
  const markCheckpointExpired = useCommanderDecisionStore((s) => s.markCheckpointExpired);
  const resetCommanderDecisions = useCommanderDecisionStore((s) => s.resetCommanderDecisions);

  const selectedFloorId = useUiStore((s) => s.selectedFloorId);
  const selectedRoomId = useUiStore((s) => s.selectedRoomId);
  const selectedFirefighterId = useUiStore((s) => s.selectedFirefighterId);
  const cameraPreset = useUiStore((s) => s.cameraPreset);
  const selectFloor = useUiStore((s) => s.selectFloor);
  const selectRoom = useUiStore((s) => s.selectRoom);
  const selectMission = useUiStore((s) => s.selectMission);
  const selectFirefighter = useUiStore((s) => s.selectFirefighter);
  const setFloorIsolationOnly = useUiStore((s) => s.setFloorIsolationOnly);
  const setCameraPreset = useUiStore((s) => s.setCameraPreset);
  const triggerCameraReset = useUiStore((s) => s.triggerCameraReset);
  const setCurrentTick = useUiStore((s) => s.setCurrentTick);

  const fps = useFpsMonitor(true);
  const [tabletExpanded, setTabletExpanded] = useState(false);
  const [activeCenterModule, setActiveCenterModule] = useState<TabletCenterModule>('map');
  const [selectedResponderId, setSelectedResponderId] = useState<string | null>(null);
  const [qnxShowcaseOpen, setQnxShowcaseOpen] = useState(false);
  const [qnxArchOverlayOpen, setQnxArchOverlayOpen] = useState(false);
  const uiAudioEnabled = useAudioSettingsStore((s) => s.audioEnabled);
  const audioMuted = useAudioSettingsStore((s) => s.muted);
  const captionsEnabled = useAudioSettingsStore((s) => s.captionsEnabled);
  const setUiAudioEnabled = useAudioSettingsStore((s) => s.setAudioEnabled);
  const [audioCaption, setAudioCaption] = useState<AudioCaptionState | null>(null);
  const [aiNarrationActive, setAiNarrationActive] = useState(false);

  const guidedModeEnabled = useGuidedGameplayStore((s) => s.guidedModeEnabled);
  const briefingAcknowledged = useGuidedGameplayStore((s) => s.briefingAcknowledged);
  const pausedCheckpointIds = useGuidedGameplayStore((s) => s.pausedCheckpointIds);
  const acceptedBanner = useGuidedGameplayStore((s) => s.acceptedBanner);
  const missionCompleteDismissed = useGuidedGameplayStore((s) => s.missionCompleteDismissed);
  const setGuidedModeEnabled = useGuidedGameplayStore((s) => s.setGuidedModeEnabled);
  const acknowledgeBriefing = useGuidedGameplayStore((s) => s.acknowledgeBriefing);
  const markCheckpointPaused = useGuidedGameplayStore((s) => s.markCheckpointPaused);
  const setAcceptedBanner = useGuidedGameplayStore((s) => s.setAcceptedBanner);
  const dismissMissionComplete = useGuidedGameplayStore((s) => s.dismissMissionComplete);
  const resetGuidedGameplay = useGuidedGameplayStore((s) => s.resetGuidedGameplay);

  const handleSelectModule = useCallback(
    (mod: TabletCenterModule) => {
      playTabletUiCue('click', uiAudioEnabled);
      setQnxShowcaseOpen(false);
      setActiveCenterModule(mod);
    },
    [uiAudioEnabled]
  );

  const handleCommandWithCue = useCallback(
    (cmdInput: IssueCommandInput) => {
      playTabletUiCue('command', uiAudioEnabled);
      issueCommand(cmdInput);
    },
    [issueCommand, uiAudioEnabled]
  );

  // Keyboard shortcuts Alt+1..9 for rapid tactical tab switching
  useEffect(() => {
    const shortcutModules: readonly TabletCenterModule[] = [
      'decisions',
      'teams',
      'assignments',
      'resources',
      'medical',
      'communications',
      'map',
      'advisor',
      'objectives'
    ];
    const onKeyDown = (e: KeyboardEvent) => {
      if (!e.altKey) return;
      const idx = Number(e.key) - 1;
      if (idx >= 0 && idx < shortcutModules.length) {
        e.preventDefault();
        handleSelectModule(shortcutModules[idx]!);
      }
    };
    window.addEventListener('keydown', onKeyDown);
    return () => window.removeEventListener('keydown', onKeyDown);
  }, [handleSelectModule]);

  const scenario = getScenarioById(scenarioId);
  const chapter = scenario.chapters[chapterIndex] ?? scenario.chapters[0]!;

  // Authoritative StoryClock Mission Timer & Progress (zero local intervals)
  const { elapsedS: missionElapsedS } = useMemo(
    () => computeScenarioElapsedSeconds(scenario.chapters, chapterIndex, chapterProgress),
    [scenario.chapters, chapterIndex, chapterProgress]
  );
  const storyProgressPct = Math.round(
    ((chapterIndex + chapterProgress) / scenario.chapters.length) * 100
  );

  const qnx = useMemo(() => computeQnxOrchestrationState(snapshot), [snapshot]);
  const buildingFire = useMemo(() => computeDynamicBuildingFireState(snapshot), [snapshot]);
  const tacticalData = useMemo(
    () => buildTabletTacticalData(snapshot, selectedFloorId, selectedFirefighterId, selectedRoomId),
    [snapshot, selectedFloorId, selectedFirefighterId, selectedRoomId]
  );

  const missionStatus = useMemo(
    () => deriveMissionStatus(playing, chapterIndex, chapterProgress, snapshot),
    [playing, chapterIndex, chapterProgress, snapshot]
  );
  const emergencyLevel = useMemo(
    () => deriveEmergencyLevel(scenarioId, chapterIndex, chapterProgress, snapshot),
    [scenarioId, chapterIndex, chapterProgress, snapshot]
  );
  const systemHealth = useMemo(
    () => deriveSystemHealthMetrics(snapshot, playing, speed, fps, qnx),
    [snapshot, playing, speed, fps, qnx]
  );

  const ackSet = useMemo(() => new Set(acknowledgedRadioIds), [acknowledgedRadioIds]);
  const readSet = useMemo(() => new Set(readRadioIds), [readRadioIds]);
  const rawRadioState = useMemo(
    () =>
      evaluateMissionRadioState({
        scenario,
        missionElapsedS,
        snapshot,
        acknowledgedIds: ackSet,
        readIds: readSet
      }),
    [scenario, missionElapsedS, snapshot, ackSet, readSet]
  );

  // Merge Commander Decision Radio transmissions into Radio Feed cleanly
  const radioState: MissionRadioState = useMemo(() => {
    const commandTxs: RadioTransmission[] = issuedCommands.map((cmd) => ({
      id: `tx-${cmd.id}`,
      timestampMs: snapshot.timestampMs,
      missionTimeLabel: cmd.issuedTimeLabel,
      missionTimeS: cmd.issuedAtS,
      storyTick: Number(snapshot.tick.toFixed(1)),
      scenarioId: scenario.id,
      scenarioTitle: scenario.title,
      chapterIndex,
      chapterTitle: chapter.title,
      speaker: 'Commander',
      role: 'Incident Commander',
      channel: teamToChannel(cmd.team),
      priority: cmd.status === 'Warning' ? 'WARNING' : 'INFO',
      kind: 'Team Report',
      transcript: `${cmd.command} → ${cmd.targetLabel}. (${cmd.qnxFeedback})`,
      audioPlaceholder: `CMD-NET • ${cmd.issuedTimeLabel}`,
      location: cmd.targetLabel,
      targetTeam: cmd.team,
      requiresAcknowledgement: false,
      status: 'Acknowledged'
    }));

    const delivered = [
      ...rawRadioState.delivered.filter((t) => t.channel !== 'ROBOTICS'),
      ...commandTxs
    ].sort((a, b) => a.missionTimeS - b.missionTimeS);
    const queue = rawRadioState.queue.filter((t) => t.channel !== 'ROBOTICS');
    const channels = rawRadioState.channels.filter((c) => c.id !== 'ROBOTICS');
    const notifications = rawRadioState.notifications.filter((n) => n.channel !== 'ROBOTICS');
    return {
      ...rawRadioState,
      delivered,
      queue,
      channels,
      notifications,
      activeTransmission: delivered.length > 0 ? delivered[delivered.length - 1]! : null
    };
  }, [
    rawRadioState,
    issuedCommands,
    snapshot.timestampMs,
    snapshot.tick,
    scenario,
    chapterIndex,
    chapter.title
  ]);

  const baseOperationsModel = useMemo(
    () =>
      buildTabletOperationsModel(
        snapshot,
        scenario,
        chapterIndex,
        missionElapsedS,
        radioState.delivered,
        qnx
      ),
    [snapshot, scenario, chapterIndex, missionElapsedS, radioState.delivered, qnx]
  );

  const decisionState = useMemo(
    () =>
      evaluateCommanderDecisionEngine({
        scenario,
        missionElapsedS,
        issuedCommands,
        decidedCheckpointIds: decidedCheckpoints,
        operations: baseOperationsModel,
        snapshot
      }),
    [scenario, missionElapsedS, issuedCommands, decidedCheckpoints, baseOperationsModel, snapshot]
  );

  // Mark any newly expired decision checkpoint cleanly
  useEffect(() => {
    for (const cpId of decisionState.expiredCheckpointIds) {
      if (!loggedExpiredCheckpoints.includes(cpId)) {
        markCheckpointExpired(cpId);
      }
    }
  }, [decisionState.expiredCheckpointIds, loggedExpiredCheckpoints, markCheckpointExpired]);

  // Apply interactive Commander Team execution stage onto Operations responders cleanly
  const operationsModel = useMemo(() => {
    const updatedResponders = baseOperationsModel.responders.map((resp) => {
      const avail = decisionState.teamAvailability[resp.team];
      if (!avail?.activeCommand) return resp;
      const stageMap: Partial<Record<typeof avail.executionStage, EmergencyResponder['status']>> = {
        MOVING: 'MOVING',
        ARRIVED: 'SEARCHING',
        SEARCHING: 'SEARCHING',
        CONTAINING: 'CONTAINING',
        SUPPRESSING: 'SUPPRESSING',
        RESCUING: 'RESCUING',
        RETURNING: 'EVACUATING',
        STANDBY: 'STANDBY'
      };
      return {
        ...resp,
        status: stageMap[avail.executionStage] ?? resp.status,
        assignment: `${avail.activeCommand.command} — ${avail.activeCommand.targetLabel}`
      };
    });
    return {
      ...baseOperationsModel,
      responders: updatedResponders
    };
  }, [baseOperationsModel, decisionState.teamAvailability]);

  // Combine deterministic StoryClock mission log with interactive Commander actions & expirations
  const missionLog: readonly MissionLogEntry[] = useMemo(() => {
    const base = deriveMissionLogEntries(scenario, chapterIndex, missionElapsedS, snapshot);
    const cmdEntries: MissionLogEntry[] = issuedCommands.map((cmd) => ({
      id: `log-${cmd.id}`,
      timestampLabel: cmd.issuedTimeLabel,
      elapsedS: cmd.issuedAtS,
      summary: `CMD [${cmd.team}]: ${cmd.command} @ ${cmd.targetLabel} — ${cmd.resultSummary}`,
      severity: cmd.status === 'Warning' ? 'warning' : 'success'
    }));
    const expiredEntries: MissionLogEntry[] = loggedExpiredCheckpoints.map((cpId, i) => ({
      id: `log-exp-${cpId}`,
      timestampLabel: formatDurationSeconds(missionElapsedS),
      elapsedS: missionElapsedS + i * 0.01,
      summary: `QNX: No commander response on decision window (${cpId}).`,
      severity: 'warning'
    }));
    return [...base, ...cmdEntries, ...expiredEntries].sort((a, b) => a.elapsedS - b.elapsedS);
  }, [scenario, chapterIndex, missionElapsedS, snapshot, issuedCommands, loggedExpiredCheckpoints]);

  // Phase 12.6 Read-Only QNX Tactical Advisor (strictly advisory, zero execution authority)
  const advisorState = useMemo(
    () =>
      evaluateQnxAdvisorState({
        snapshot,
        scenario,
        chapterIndex,
        chapterProgress,
        missionElapsedS,
        operations: operationsModel,
        decisionState,
        issuedCommands,
        loggedExpiredCheckpoints,
        facilitySystems,
        qnx,
        radioDelivered: radioState.delivered,
        missionStatus,
        emergencyLevel
      }),
    [
      snapshot,
      scenario,
      chapterIndex,
      chapterProgress,
      missionElapsedS,
      operationsModel,
      decisionState,
      issuedCommands,
      loggedExpiredCheckpoints,
      facilitySystems,
      qnx,
      radioState.delivered,
      missionStatus,
      emergencyLevel
    ]
  );

  // Phase 12.7 Deterministic Dynamic Mission Objectives & Incident Evolution
  const missionState = useMemo(
    () =>
      evaluateDynamicMissionState({
        scenario,
        chapterIndex,
        chapterProgress,
        missionElapsedS,
        snapshot,
        decisionState,
        issuedCommands,
        facilitySystems,
        radioDelivered: radioState.delivered,
        advisorState
      }),
    [
      scenario,
      chapterIndex,
      chapterProgress,
      missionElapsedS,
      snapshot,
      decisionState,
      issuedCommands,
      facilitySystems,
      radioState.delivered,
      advisorState
    ]
  );

  // Phase 12.8 Multi-Outcome Consequence & Mission Analytics Engine
  const analyticsState = useMemo(
    () =>
      evaluateCommanderConsequences({
        scenario,
        missionElapsedS,
        snapshot,
        operations: operationsModel,
        decisionState,
        issuedCommands,
        loggedExpiredCheckpoints,
        facilitySystems,
        radioDelivered: radioState.delivered,
        advisorState,
        missionState
      }),
    [
      scenario,
      missionElapsedS,
      snapshot,
      operationsModel,
      decisionState,
      issuedCommands,
      loggedExpiredCheckpoints,
      facilitySystems,
      radioState.delivered,
      advisorState,
      missionState
    ]
  );

  // Phase 12.9 After Action Review, Scoring & Printable ICS Report
  const aarState = useMemo(
    () =>
      evaluateAfterActionReview({
        scenario,
        commanderName: 'Revanth Acharya',
        missionElapsedS,
        snapshot,
        operations: operationsModel,
        decisionState,
        issuedCommands,
        loggedExpiredCheckpoints,
        facilitySystems,
        radioDelivered: radioState.delivered,
        advisorState,
        missionState,
        analytics: analyticsState
      }),
    [
      scenario,
      missionElapsedS,
      snapshot,
      operationsModel,
      decisionState,
      issuedCommands,
      loggedExpiredCheckpoints,
      facilitySystems,
      radioState.delivered,
      advisorState,
      missionState,
      analyticsState
    ]
  );

  const resetAllSynchronizedState = (nextScenarioId?: string) => {
    MissionVoice.reset(false);
    playTabletUiCue('mapSync', uiAudioEnabled);
    if (nextScenarioId !== undefined) {
      setScenarioId(nextScenarioId);
    } else {
      restartScenario();
    }
    resetCommanderDecisions();
    resetGuidedGameplay();
    setCurrentTick(0);
    selectFloor(2);
    selectRoom(null);
    selectMission(null);
    selectFirefighter(1);
    setFloorIsolationOnly(false);
    setSelectedResponderId(null);
    triggerCameraReset();
  };

  // Phase 13.1 Guided Tactical Gameplay Loop Models & Auto-Pause Synchronization
  const briefingModel = useMemo(
    () => buildMissionBriefingModel(scenario, 'Revanth Acharya', operationsModel, missionState),
    [scenario, operationsModel, missionState]
  );

  const guidedCheckpointPkg = useMemo(() => {
    if (!decisionState.activeCheckpoint) return null;
    return buildGuidedCheckpointPackage(
      decisionState.activeCheckpoint,
      scenario,
      chapter,
      missionElapsedS,
      snapshot,
      advisorState,
      radioState,
      decisionState,
      missionState
    );
  }, [
    decisionState,
    scenario,
    chapter,
    missionElapsedS,
    snapshot,
    advisorState,
    radioState,
    missionState
  ]);

  const activeCp = decisionState.activeCheckpoint;
  const isGuidedCheckpointPause =
    guidedModeEnabled && activeCp !== null && pausedCheckpointIds.includes(activeCp.id) && !playing;

  // Step 1 & 2: Auto-pause StoryClock & focus Digital Twin floor when a new tactical checkpoint triggers during playback
  useEffect(() => {
    if (!guidedModeEnabled || !playing || !activeCp) return;
    if (!pausedCheckpointIds.includes(activeCp.id)) {
      markCheckpointPaused(activeCp.id);
      setPlaying(false);
      selectFloor(activeCp.affectedFloors[0] ?? 2);
      playTabletUiCue('radio', uiAudioEnabled);
    }
  }, [
    guidedModeEnabled,
    playing,
    activeCp,
    pausedCheckpointIds,
    markCheckpointPaused,
    setPlaying,
    selectFloor,
    uiAudioEnabled
  ]);

  // Phase 13.2 Synchronized Snapshot Projection & Deterministic Validation
  const synchronizedSnapshot = useMemo(
    () => deriveSynchronizedSnapshot(snapshot, facilitySystems, issuedCommands),
    [snapshot, facilitySystems, issuedCommands]
  );

  const syncValidation = useMemo(
    () =>
      validateMissionSynchronization({
        scenario,
        chapterIndex,
        missionElapsedS,
        snapshot: synchronizedSnapshot,
        decisionState,
        radioState,
        missionState,
        missionLog,
        issuedCommands
      }),
    [
      scenario,
      chapterIndex,
      missionElapsedS,
      synchronizedSnapshot,
      decisionState,
      radioState,
      missionState,
      missionLog,
      issuedCommands
    ]
  );

  // Freeze Narration whenever simulation paused, briefing open, checkpoint overlay active, or mission complete
  useEffect(() => {
    const shouldPauseVoice =
      !playing || isGuidedCheckpointPause || missionStatus === 'MISSION COMPLETE';
    setVoicePaused(shouldPauseVoice);
  }, [playing, isGuidedCheckpointPause, missionStatus, setVoicePaused]);

  // Freeze StoryClock at Mission Complete
  useEffect(() => {
    if (guidedModeEnabled && missionStatus === 'MISSION COMPLETE' && playing) {
      setPlaying(false);
      playTabletUiCue('complete', uiAudioEnabled);
    }
  }, [guidedModeEnabled, missionStatus, playing, setPlaying, uiAudioEnabled]);

  const handleGuidedChoice = useCallback(
    (opt: DecisionChoiceOption) => {
      if (!activeCp) return;
      handleCommandWithCue({
        missionElapsedS,
        command: opt.command,
        team: opt.team,
        targetLabel: opt.targetLabel,
        floorId: opt.floorId,
        checkpointId: activeCp.id
      });
      // Synchronize Digital Twin camera focus with dispatched team/floor
      selectFloor(opt.floorId);
      const matchedResp = operationsModel.responders.find((r) => r.team === opt.team);
      if (matchedResp) {
        selectRoom(matchedResp.roomId);
      }
      setAcceptedBanner({
        command: opt.label,
        team: opt.team,
        radioReply: `${opt.team} copies. Mobilizing — executing ${opt.command.toLowerCase()}.`
      });
      setPlaying(true);
      window.setTimeout(() => {
        setAcceptedBanner(null);
      }, 4200);
    },
    [
      activeCp,
      handleCommandWithCue,
      missionElapsedS,
      operationsModel.responders,
      selectFloor,
      selectRoom,
      setAcceptedBanner,
      setPlaying
    ]
  );

  const handleSelectResponder = (responder: EmergencyResponder) => {
    setSelectedResponderId(responder.id);
    selectFloor(responder.floorId);
    selectRoom(responder.roomId);
  };

  const handleGlobalSearchSelect = (match: GlobalSearchMatch) => {
    selectFloor(match.floorId);
    if (match.roomId !== undefined) {
      selectRoom(match.roomId);
    }
    if (match.responderId) {
      setSelectedResponderId(match.responderId);
      setActiveCenterModule('teams');
    } else {
      setActiveCenterModule('map');
    }
  };

  const handleBootFlyInComplete = useCallback(() => {
    setCameraPreset('GuidedTour');
    if (chapter.focusFloorId !== null) {
      selectFloor(chapter.focusFloorId);
      setFloorIsolationOnly(true);
    }
  }, [chapter.focusFloorId, selectFloor, setCameraPreset, setFloorIsolationOnly]);

  const bootMissionPackage = useMemo(
    () => ({
      missionName: scenario.title,
      threatLevel: emergencyLevel,
      incidentType: scenario.category,
      weather: briefingModel.weatherLabel,
      initialResponders: operationsModel.responders.length,
      buildingOccupancy: snapshot.occupants.length,
      durationEstimate: formatDurationSeconds(
        scenario.chapters.reduce((sum, c) => sum + c.estimatedDurationS, 0)
      ),
      primaryObjectives: missionState.objectives
        .filter((o) => o.category === 'Primary')
        .slice(0, 3)
        .map((o) => o.title),
      secondaryObjectives: missionState.objectives
        .filter((o) => o.category === 'Secondary' || o.category === 'Optional')
        .slice(0, 2)
        .map((o) => o.title)
    }),
    [
      scenario,
      emergencyLevel,
      briefingModel.weatherLabel,
      operationsModel.responders.length,
      snapshot.occupants.length,
      missionState.objectives
    ]
  );

  // Phase 13.3 Synchronized AudioDirector Orchestration (zero independent audio loops)
  const audioStage =
    missionStatus === 'MISSION COMPLETE'
      ? 'MISSION_COMPLETE'
      : isGuidedCheckpointPause
        ? 'CHECKPOINT_PAUSE'
        : acceptedBanner
          ? 'COMMAND_ACCEPTED'
          : !briefingAcknowledged && !playing && missionElapsedS === 0
            ? 'BRIEFING'
            : 'RUNNING';

  const incidentAudioSeverity = useMemo(
    () =>
      classifyIncidentAudioSeverity(
        chapterIndex,
        advisorState.buildingAnalysis,
        synchronizedSnapshot,
        missionStatus === 'MISSION COMPLETE'
      ),
    [chapterIndex, advisorState.buildingAnalysis, synchronizedSnapshot, missionStatus]
  );

  useEffect(() => {
    AudioDirector.syncFrame({
      scenarioId: scenario.id,
      chapterIndex,
      missionElapsedS,
      stage: audioStage,
      inAarView: activeCenterModule === 'aar' || activeCenterModule === 'report',
      snapshot: synchronizedSnapshot,
      buildingAnalysis: advisorState.buildingAnalysis,
      facilitySystems,
      activeTransmission: radioState.activeTransmission,
      aiNarrationActive,
      severity: incidentAudioSeverity
    });
  }, [
    scenario.id,
    chapterIndex,
    missionElapsedS,
    audioStage,
    activeCenterModule,
    synchronizedSnapshot,
    advisorState.buildingAnalysis,
    facilitySystems,
    radioState.activeTransmission,
    aiNarrationActive,
    incidentAudioSeverity
  ]);

  useEffect(() => {
    const unsubCap = MissionVoice.subscribeCaption(setAudioCaption);
    const unsubSpeak = MissionVoice.subscribeAiSpeaking(setAiNarrationActive);
    return () => {
      unsubCap();
      unsubSpeak();
    };
  }, []);

  const audioPlayable = uiAudioEnabled && !audioMuted;

  useEffect(() => {
    MissionVoice.syncAudioEnabled(audioPlayable);
  }, [audioPlayable]);

  // Mission Opening Sequence (triggers once when WebAudio is active during boot/briefing)
  useEffect(() => {
    if (!audioPlayable || playing || missionElapsedS > 0) return;
    AudioDirector.playEmergencyAlarmPulse();
    for (const cue of OPENING_SEQUENCE_CUES) {
      MissionVoice.enqueue(cue, true);
    }
    MissionVoice.enqueue(
      {
        key: `open-scenario-${scenario.id}`,
        priority: 'ai-narration',
        speaker: 'COMMAND AI',
        text: `${scenario.originZone}.`
      },
      true
    );
  }, [audioPlayable, playing, missionElapsedS, scenario.id, scenario.originZone]);

  // Event-Based AI Incident Commander Narration (deduplicated per scenario)
  useEffect(() => {
    if (!audioPlayable) return;
    const cues = evaluateCommanderAudioEvents({
      scenarioId: scenario.id,
      scenarioTitle: scenario.title,
      chapterIndex,
      snapshot: synchronizedSnapshot,
      analysis: advisorState.buildingAnalysis,
      playing,
      missionComplete: missionStatus === 'MISSION COMPLETE'
    });
    for (const cue of cues) {
      if (cue.priority === 'emergency-alert') {
        AudioDirector.playEmergencyAlarmPulse();
      }
      MissionVoice.enqueue(cue, true);
    }
  }, [
    audioPlayable,
    scenario.id,
    scenario.title,
    chapterIndex,
    synchronizedSnapshot,
    advisorState.buildingAnalysis,
    playing,
    missionStatus
  ]);

  // Auto Director synchronized camera callouts
  useEffect(() => {
    if (!playing) return;
    playTabletUiCue('cameraFocus', audioPlayable);
    const camCue = resolveCameraDirectorAnnouncement(cameraPreset);
    if (camCue && audioPlayable) {
      MissionVoice.enqueue(camCue, true, true);
    }
  }, [cameraPreset, playing, audioPlayable]);

  // Floor switch UI tactile audio
  useEffect(() => {
    if (!audioPlayable || missionElapsedS === 0) return;
    playTabletUiCue('floorChanged', true);
  }, [selectedFloorId, audioPlayable, missionElapsedS]);

  // Layer 2: Continuous Severity-Paced Background Radio Chatter
  useEffect(() => {
    if (!audioPlayable || !playing || missionStatus === 'MISSION COMPLETE') return undefined;
    let cursor = Math.floor(missionElapsedS) % RADIO_CHATTER_LIBRARY.length;
    const intervalMs = resolveRadioChatterIntervalMs(incidentAudioSeverity);

    const timer = window.setInterval(() => {
      const clip = RADIO_CHATTER_LIBRARY[cursor % RADIO_CHATTER_LIBRARY.length]!;
      cursor += 1;
      AudioDirector.triggerRadioEffect(
        `${clip.key}-${cursor}`,
        clip.channel ?? 'ALPHA TEAM',
        clip.text
      );
      MissionVoice.enqueue(
        {
          ...clip,
          key: `${clip.key}-loop-${cursor}`,
          priority: 'radio-chatter'
        },
        true,
        true
      );
    }, intervalMs);

    return () => window.clearInterval(timer);
  }, [audioPlayable, playing, missionStatus, incidentAudioSeverity, missionElapsedS]);

  const [audioAutoplayBlocked, setAudioAutoplayBlocked] = useState(false);

  useEffect(() => {
    let active = true;
    const hasWebAudio =
      typeof window !== 'undefined' &&
      Boolean(
        window.AudioContext ??
          (window as unknown as { webkitAudioContext?: typeof AudioContext }).webkitAudioContext
      );

    if (hasWebAudio) {
      void AudioDirector.unlockAutoplay().then((status) => {
        if (!active) return;
        if (status === 'running') {
          useAudioSettingsStore.getState().setAudioEnabled(true);
        } else {
          setAudioAutoplayBlocked(true);
        }
      });
    }

    const handleFirstInteraction = () => {
      if (hasWebAudio) {
        useAudioSettingsStore.getState().setAudioEnabled(true);
        void AudioDirector.unlockAutoplay().then((status) => {
          if (active && status === 'running') {
            setAudioAutoplayBlocked(false);
          }
        });
      }
      setAudioAutoplayBlocked(false);
      window.removeEventListener('pointerdown', handleFirstInteraction);
      window.removeEventListener('keydown', handleFirstInteraction);
    };

    window.addEventListener('pointerdown', handleFirstInteraction, { once: true });
    window.addEventListener('keydown', handleFirstInteraction, { once: true });

    return () => {
      active = false;
      window.removeEventListener('pointerdown', handleFirstInteraction);
      window.removeEventListener('keydown', handleFirstInteraction);
      AudioDirector.disposeAll();
    };
  }, []);

  return (
    <motion.div
      initial={{ opacity: 0.94 }}
      animate={{ opacity: 1 }}
      transition={{ duration: 0.16, ease: 'easeOut' }}
      aria-label="Commander Tablet Console"
      className="relative flex h-full min-h-[620px] flex-col gap-2 text-xs text-gray-100"
    >
      {audioAutoplayBlocked && (
        <div
          role="status"
          aria-live="polite"
          className="flex items-center justify-center rounded bg-[#141a24] px-3 py-1.5 text-xs text-blue-200"
        >
          Click anywhere to enable mission audio.
        </div>
      )}
      {captionsEnabled && audioCaption && (
        <div
          role="status"
          aria-live="polite"
          aria-label="Live EOC Audio Caption"
          className="flex items-center justify-center gap-2 rounded bg-[#10151f] px-3 py-1 font-mono text-xs text-gray-100"
        >
          <span
            className={`font-semibold ${
              audioCaption.priority === 'emergency-alert'
                ? 'text-red-400'
                : audioCaption.priority === 'radio-chatter'
                  ? 'text-blue-300'
                  : 'text-emerald-300'
            }`}
          >
            [{audioCaption.speaker}]
          </span>
          <span>{audioCaption.text}</span>
        </div>
      )}
      <QnxBootOverlay
        audioEnabled={uiAudioEnabled}
        commanderName="Revanth Acharya"
        missionPackage={bootMissionPackage}
        onComplete={handleBootFlyInComplete}
      />
      <QnxArchitectureOverlay
        open={qnxArchOverlayOpen}
        activeHopIndex={Math.floor(missionElapsedS * 2 + snapshot.tick)}
        onClose={() => setQnxArchOverlayOpen(false)}
      />
      {/* Synchronized Split-Screen Workspace: 65% Digital Twin Hero / 35% Commander Panel */}
      <div
        className={`grid min-h-0 flex-1 grid-cols-1 gap-3 ${
          tabletExpanded ? 'lg:grid-cols-1' : 'lg:grid-cols-[65fr_35fr]'
        }`}
      >
        {/* LEFT PANE (65%): Dominant Real-Time Factory Digital Twin */}
        {!tabletExpanded && (
          <section
            aria-label="Synchronized Factory Simulation View"
            className="fv-bezel flex min-h-[420px] flex-col overflow-hidden rounded-md bg-[#0b0d12]"
          >
            <div className="flex flex-wrap items-center justify-between gap-2 border-b border-[#2b313d] bg-[#111318] px-3 py-1.5 text-[11px]">
              <div className="flex items-center gap-2">
                <span className="h-2 w-2 rounded-full bg-blue-500" aria-hidden="true" />
                <span className="font-semibold uppercase tracking-wider text-gray-200">
                  Factory Simulation (3D Twin)
                </span>
              </div>
              <div className="flex items-center gap-1.5 font-mono text-[10px]">
                <label htmlFor="tablet-scenario-sync" className="visually-hidden">
                  Synchronized Scenario
                </label>
                <select
                  id="tablet-scenario-sync"
                  value={scenarioId}
                  onChange={(e) => resetAllSynchronizedState(e.target.value)}
                  className="rounded-sm border border-[#2b313d] bg-[#0c0e12] px-1.5 py-0.5 text-[10px] text-gray-200"
                >
                  {SCENARIO_CATALOG.map((sc) => (
                    <option key={sc.id} value={sc.id}>
                      {sc.title}
                    </option>
                  ))}
                </select>
                <button
                  type="button"
                  onClick={() => {
                    playTabletUiCue(playing ? 'missionPause' : 'missionResume', uiAudioEnabled);
                    setPlaying(!playing);
                  }}
                  aria-label={playing ? 'Pause Simulation' : 'Start Simulation'}
                  className="inline-flex items-center gap-1 rounded-sm border border-[#2b313d] bg-[#161920] px-2 py-0.5 text-gray-100 hover:border-blue-500"
                >
                  {playing ? (
                    <>
                      <Pause className="h-3 w-3 text-amber-400" aria-hidden="true" />
                      Pause
                    </>
                  ) : (
                    <>
                      <Play className="h-3 w-3 text-emerald-400" aria-hidden="true" />
                      Play
                    </>
                  )}
                </button>
                <button
                  type="button"
                  onClick={() => resetAllSynchronizedState()}
                  aria-label="Reset Simulation"
                  className="inline-flex items-center rounded-sm border border-[#2b313d] bg-[#161920] p-1 text-gray-300 hover:border-gray-400"
                >
                  <RotateCcw className="h-3 w-3" aria-hidden="true" />
                </button>
              </div>
            </div>

            <div className="relative min-h-[320px] flex-1">
              <DigitalTwinCanvas snapshot={synchronizedSnapshot} />
              {isGuidedCheckpointPause && (
                <div
                  aria-label="Digital Twin Incident Focus Overlay"
                  className="pointer-events-none absolute inset-0 bg-black/35 ring-2 ring-inset ring-red-500/70 transition-opacity duration-200"
                >
                  <div className="m-2 inline-flex items-center gap-1.5 rounded-sm border border-red-500/80 bg-[#1a0d10]/90 px-2 py-0.5 font-mono text-[9px] font-bold text-red-200">
                    <span className="h-2 w-2 animate-ping rounded-full bg-red-500" />
                    INCIDENT FOCUS: {scenario.originZone.toUpperCase()} (PAUSED FOR COMMAND)
                  </div>
                </div>
              )}
            </div>

            <div className="flex items-center justify-between border-t border-[#2b313d] bg-[#0e1015] px-3 py-1 font-mono text-[10px] text-gray-400">
              <span>
                CH {String(chapter.index).padStart(2, '0')} • {chapter.title}
              </span>
              <span className={syncValidation.synchronized ? 'text-emerald-400' : 'text-amber-300'}>
                {syncValidation.synchronized
                  ? `MOVIE ↔ TABLET SYNCED (${syncValidation.checksPassed}/${syncValidation.checksTotal})`
                  : `SYNC AUDIT (${syncValidation.warnings.length} WARN)`}
              </span>
            </div>
          </section>
        )}

        {/* RIGHT PANE (35%): Calm Incident Commander Terminal */}
        <section
          aria-label="Incident Commander Tactical Tablet"
          className="fv-bezel flex min-h-[540px] flex-col overflow-hidden rounded-md bg-[#0c0e12]"
        >
          {/* Minimal Commander Bezel Controls */}
          <div className="flex items-center justify-between bg-[#08090c] px-4 py-1.5 font-mono text-[10px] text-gray-400">
            <span className="font-semibold tracking-wider text-gray-300">INCIDENT COMMAND</span>
            <div className="flex items-center gap-1.5">
              <button
                type="button"
                onClick={() => setQnxShowcaseOpen((v) => !v)}
                aria-pressed={qnxShowcaseOpen}
                aria-label="Toggle QNX RTOS Showcase"
                className={`inline-flex items-center gap-1 rounded-sm border px-1.5 py-0.5 text-[9px] ${
                  qnxShowcaseOpen
                    ? 'border-blue-500 bg-blue-950/70 text-blue-200'
                    : 'border-[#2b313d] bg-[#14171f] text-gray-300 hover:border-blue-500'
                }`}
              >
                QNX RTOS
              </button>
              <button
                type="button"
                onClick={() => setQnxArchOverlayOpen(true)}
                aria-label="Open QNX Architecture Overlay"
                className="inline-flex items-center gap-1 rounded-sm border border-[#2b313d] bg-[#14171f] px-1.5 py-0.5 text-[9px] text-gray-300 hover:border-blue-500"
              >
                QNX Arch
              </button>
              <button
                type="button"
                onClick={() => setGuidedModeEnabled(!guidedModeEnabled)}
                aria-pressed={guidedModeEnabled}
                aria-label="Toggle Guided Tactical Loop"
                className={`inline-flex items-center gap-1 rounded-sm border px-1.5 py-0.5 text-[9px] ${
                  guidedModeEnabled
                    ? 'border-emerald-600/80 bg-emerald-950/60 text-emerald-200'
                    : 'border-[#2b313d] bg-[#14171f] text-gray-300'
                }`}
              >
                Guided Loop {guidedModeEnabled ? 'ON' : 'OFF'}
              </button>
              <button
                type="button"
                onClick={() => setUiAudioEnabled(!uiAudioEnabled)}
                aria-pressed={uiAudioEnabled}
                aria-label="Toggle Optional UI Sound Effects"
                className="inline-flex items-center gap-1 rounded-sm border border-[#2b313d] bg-[#14171f] px-1.5 py-0.5 text-[9px] text-gray-200 hover:border-blue-500 focus-visible:outline focus-visible:outline-2 focus-visible:outline-blue-400"
              >
                {uiAudioEnabled ? (
                  <>
                    <Volume2 className="h-2.5 w-2.5 text-emerald-400" aria-hidden="true" />
                    UI Audio ON
                  </>
                ) : (
                  <>
                    <VolumeX className="h-2.5 w-2.5 text-gray-400" aria-hidden="true" />
                    UI Audio OFF
                  </>
                )}
              </button>
              <button
                type="button"
                onClick={() => setTabletExpanded((v) => !v)}
                aria-pressed={tabletExpanded}
                className="inline-flex items-center gap-1 rounded-sm border border-[#2b313d] bg-[#14171f] px-1.5 py-0.5 text-[9px] text-gray-200 hover:border-blue-500 focus-visible:outline focus-visible:outline-2 focus-visible:outline-blue-400"
              >
                {tabletExpanded ? (
                  <>
                    <Columns2 className="h-2.5 w-2.5" aria-hidden="true" />
                    Split Screen
                  </>
                ) : (
                  <>
                    <Maximize2 className="h-2.5 w-2.5" aria-hidden="true" />
                    Expand Tablet
                  </>
                )}
              </button>
            </div>
          </div>

          {/* TOP HEADER */}
          <TabletHeaderBar
            scenarioTitle={scenario.title}
            missionStatus={missionStatus}
            feedStatus={snapshot.feedStatus}
            activeFloorLabel={tacticalData.activeFloor.label}
            commanderName="Revanth Acharya"
            missionElapsedS={missionElapsedS}
            timestampMs={snapshot.timestampMs}
            chapterIndex={chapterIndex}
            totalChapters={scenario.chapters.length}
          />

          {/* Graceful Error & Synchronization State Strips */}
          {snapshot.feedStatus !== 'Nominal' && (
            <div
              role="status"
              aria-label="Feed Synchronization Notice"
              className="border-b border-amber-700/70 bg-[#19130b] px-3 py-1 font-mono text-[9px] text-amber-200"
            >
              TELEMETRY STATUS: {snapshot.feedStatus.toUpperCase()} — Deterministic fallback state
              active without interrupting command authority.
            </div>
          )}
          {!playing && missionElapsedS > 0 && missionStatus !== 'MISSION COMPLETE' && (
            <div
              role="status"
              aria-label="Mission Paused Notice"
              className="border-b border-[#2b313d] bg-[#121620] px-3 py-1 font-mono text-[9px] text-blue-200"
            >
              MISSION PAUSED AT {formatDurationSeconds(missionElapsedS)} — Press Play to resume
              synchronized StoryClock evolution.
            </div>
          )}
          {missionStatus === 'MISSION COMPLETE' && (
            <div
              role="status"
              aria-label="Mission Complete Notice"
              className="flex items-center justify-between border-b border-emerald-700/70 bg-[#0d1813] px-3 py-1 font-mono text-[9px] text-emerald-200"
            >
              <span>
                MISSION COMPLETE — Review score ({aarState.scoring.missionScore}/1000) in After
                Action Review.
              </span>
              <button
                type="button"
                onClick={() => handleSelectModule('aar')}
                className="rounded-sm border border-emerald-600 bg-emerald-950 px-2 py-0.5 font-bold text-emerald-200 hover:bg-emerald-900"
              >
                Open AAR
              </button>
            </div>
          )}

          {/* Subtle Inline Command Confirmation (Zero Popups) */}
          {acceptedBanner && (
            <div
              role="status"
              aria-label="Command Accepted Confirmation"
              className="flex flex-wrap items-center justify-between gap-2 bg-[#0d1c15] px-4 py-1.5 font-mono text-xs text-emerald-200"
            >
              <span className="font-bold">COMMAND ACCEPTED: {acceptedBanner.command}</span>
              <span className="italic text-emerald-300">"{acceptedBanner.radioReply}"</span>
            </div>
          )}

          {/* Global Tactical Search */}
          <GlobalSearchBar
            responders={operationsModel.responders}
            entities={tacticalData.allEntities}
            onSelectResult={handleGlobalSearchSelect}
          />

          {/* Urgent Pending Decision Prompt Banner (when user is viewing other tabs) */}
          {decisionState.activeCheckpoint && activeCenterModule !== 'decisions' && (
            <div
              role="status"
              aria-label="Pending Decision Prompt"
              className="flex items-center justify-between gap-2 border-b border-amber-600/70 bg-[#1a150b] px-3 py-1 font-mono text-[10px]"
            >
              <div className="flex min-w-0 items-center gap-2">
                <ShieldAlert
                  className="h-3.5 w-3.5 shrink-0 animate-pulse text-amber-400"
                  aria-hidden="true"
                />
                <span className="font-bold text-amber-300">
                  DECISION #{decisionState.activeCheckpoint.order} (
                  {formatDurationSeconds(decisionState.remainingWindowS)})
                </span>
                <span className="truncate text-gray-100">
                  QNX Advises: {decisionState.activeCheckpoint.qnxRecommendation.suggestedAction}
                </span>
              </div>
              <button
                type="button"
                onClick={() => setActiveCenterModule('decisions')}
                className="shrink-0 rounded-sm border border-amber-500 bg-amber-600 px-2 py-0.5 text-[9px] font-bold text-black hover:bg-amber-500"
              >
                Open Decisions
              </button>
            </div>
          )}

          {/* Non-Intrusive Radio Dispatch Notification Strip when viewing Map */}
          <RadioNotificationStrip
            latestNotification={radioState.notifications[0] ?? null}
            unreadCount={radioState.unreadCount}
            activeTab={activeCenterModule === 'communications' ? 'communications' : 'map'}
            onOpenCommunications={() => setActiveCenterModule('communications')}
          />

          {/* COMMANDER BODY: Clean Vertical Stack in 35% Pane / Multi-Column when Expanded */}
          <div
            className={`min-h-0 flex-1 overflow-y-auto ${
              tabletExpanded ? 'grid grid-cols-1 lg:grid-cols-12' : 'flex flex-col'
            }`}
          >
            <div
              className={
                tabletExpanded ? 'lg:order-3 lg:col-span-4 lg:flex lg:min-h-0 lg:flex-col' : ''
              }
            >
              <SituationOverviewPanel
                snapshot={snapshot}
                scenarioTitle={scenario.title}
                originZone={scenario.originZone}
                chapter={chapter}
                activeFloorLabel={tacticalData.activeFloor.label}
                qnx={qnx}
                buildingFire={buildingFire}
                emergencyLevel={emergencyLevel}
                systemHealth={systemHealth}
                missionLog={missionLog}
                liveTelemetry={operationsModel.telemetry}
              />
            </div>

            <div
              className={
                tabletExpanded ? 'lg:order-1 lg:col-span-2 lg:flex lg:min-h-0 lg:flex-col' : ''
              }
            >
              <MiniBuildingNavigator
                floorSummaries={tacticalData.floorSummaries}
                selectedFloorId={tacticalData.activeFloor.id}
                originZone={scenario.originZone}
                onSelectFloor={selectFloor}
              />
            </div>

            <div
              className={`relative flex min-h-[340px] flex-col ${
                tabletExpanded ? 'lg:order-2 lg:col-span-6' : 'flex-1'
              }`}
            >
              <motion.div
                key={qnxShowcaseOpen ? 'qnx-rtos' : activeCenterModule}
                initial={{ opacity: 0, y: 4 }}
                animate={{ opacity: 1, y: 0 }}
                transition={{ duration: 0.16, ease: 'easeOut' }}
                className="flex min-h-0 flex-1 flex-col"
              >
                {qnxShowcaseOpen ? (
                  <QnxSystemMonitorPanel
                    qnx={qnx}
                    scenario={scenario}
                    chapterIndex={chapterIndex}
                    missionElapsedS={missionElapsedS}
                    snapshot={synchronizedSnapshot}
                    activeCheckpointPresent={Boolean(decisionState.activeCheckpoint)}
                    fps={fps}
                    synchronized={syncValidation.synchronized}
                    onHighlightRoom={(roomId, floorId) => {
                      selectRoom(roomId);
                      selectFloor(floorId);
                    }}
                    onOpenArchitectureOverlay={() => setQnxArchOverlayOpen(true)}
                  />
                ) : activeCenterModule === 'decisions' ? (
                  <DecisionCommandPanel
                    missionElapsedS={missionElapsedS}
                    decisionState={decisionState}
                    operations={operationsModel}
                    snapshot={snapshot}
                    issuedCommands={issuedCommands}
                    facilitySystems={facilitySystems}
                    onIssueCommand={handleCommandWithCue}
                  />
                ) : activeCenterModule === 'teams' ? (
                  <TeamsManagementPanel
                    responders={operationsModel.responders}
                    selectedResponderId={selectedResponderId}
                    missionElapsedS={missionElapsedS}
                    teamAvailability={decisionState.teamAvailability}
                    onSelectResponder={handleSelectResponder}
                    onIssueCommand={handleCommandWithCue}
                  />
                ) : activeCenterModule === 'assignments' ? (
                  <AssignmentsPanel assignments={operationsModel.assignments} />
                ) : activeCenterModule === 'resources' ? (
                  <ResourcesPanel resources={operationsModel.resources} />
                ) : activeCenterModule === 'medical' ? (
                  <MedicalOperationsPanel medical={operationsModel.medical} />
                ) : activeCenterModule === 'communications' ? (
                  <CommunicationsPanel
                    radioState={radioState}
                    onAcknowledge={acknowledgeRadioTransmission}
                    onMarkRead={markRadioTransmissionRead}
                  />
                ) : activeCenterModule === 'advisor' ? (
                  <AdvisorPanel advisor={advisorState} />
                ) : activeCenterModule === 'objectives' ? (
                  <ObjectivesPanel missionState={missionState} />
                ) : activeCenterModule === 'analytics' ? (
                  <MissionAnalyticsPanel analytics={analyticsState} />
                ) : activeCenterModule === 'aar' ? (
                  <AfterActionReviewPanel aar={aarState} commanderName="Revanth Acharya" />
                ) : activeCenterModule === 'report' ? (
                  <MissionReportPreview report={aarState.report} />
                ) : (
                  <TacticalBuildingMap
                    snapshot={snapshot}
                    activeFloor={tacticalData.activeFloor}
                    entitiesOnFloor={tacticalData.entitiesOnFloor}
                    selectedRoomId={selectedRoomId}
                    resetNonce={resetNonce}
                    missionElapsedS={missionElapsedS}
                    selectedMapTeam={selectedMapTeam}
                    teamAvailability={decisionState.teamAvailability}
                    onSelectMapTeam={setSelectedMapTeam}
                    onIssueCommand={handleCommandWithCue}
                    onSelectRoom={(roomId, floorId) => {
                      selectRoom(roomId);
                      selectFloor(floorId);
                    }}
                    onSelectFirefighter={(ffId) => selectFirefighter(ffId)}
                  />
                )}
              </motion.div>

              {/* Phase 13.1 Guided Tactical Gameplay Overlays (Non-destructive over center pane) */}
              {guidedModeEnabled &&
                !briefingAcknowledged &&
                !playing &&
                missionElapsedS === 0 &&
                activeCenterModule === 'map' && (
                  <div className="absolute inset-0 z-20 flex flex-col">
                    <MissionBriefingCard
                      briefing={briefingModel}
                      onBeginMission={() => {
                        acknowledgeBriefing();
                        setPlaying(true);
                        playTabletUiCue('command', uiAudioEnabled);
                        MissionVoice.enqueue(
                          {
                            key: `deploy-resp-${scenario.id}`,
                            priority: 'ai-narration',
                            speaker: 'COMMAND AI',
                            text: 'Deploying emergency response.'
                          },
                          uiAudioEnabled && !audioMuted
                        );
                      }}
                      onSwitchToClassic={() => acknowledgeBriefing()}
                    />
                  </div>
                )}

              {isGuidedCheckpointPause && guidedCheckpointPkg && (
                <div className="absolute inset-0 z-30 flex flex-col">
                  <TacticalIncidentOverlay
                    pkg={guidedCheckpointPkg}
                    onSelectChoice={handleGuidedChoice}
                  />
                </div>
              )}

              {guidedModeEnabled &&
                missionStatus === 'MISSION COMPLETE' &&
                !missionCompleteDismissed && (
                  <div className="absolute inset-0 z-30 flex flex-col">
                    <MissionCompleteOverlay
                      scenarioTitle={scenario.title}
                      aar={aarState}
                      onOpenModule={(mod) => {
                        dismissMissionComplete();
                        handleSelectModule(mod);
                      }}
                      onReplayMission={() => resetAllSynchronizedState()}
                      onDismiss={dismissMissionComplete}
                    />
                  </div>
                )}
            </div>
          </div>

          {/* BOTTOM PANEL: Command Dock */}
          <TabletCommandDock
            activeModule={activeCenterModule}
            unreadRadioCount={radioState.unreadCount}
            activeTeamsCount={operationsModel.telemetry.activeTeams}
            pendingDecisionsCount={decisionState.pendingCount}
            activeObjectivesCount={missionState.currentObjectives.length}
            onSelectModule={handleSelectModule}
          />

          {/* PERSISTENT STATUS BAR */}
          <TabletStatusBar
            missionElapsedS={missionElapsedS}
            tick={snapshot.tick}
            chapterIndex={chapterIndex}
            totalChapters={scenario.chapters.length}
            storyProgressPct={storyProgressPct}
            playing={playing}
            emergencyLevel={emergencyLevel}
            qnxStatus={qnx.missionState.determinismStatus}
            snapshotVersion={snapshot.versions.snapshotVersion}
            fps={fps}
          />
        </section>
      </div>
    </motion.div>
  );
}
