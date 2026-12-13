import { describe, expect, it } from 'vitest';
import { buildSimulatedSnapshotAtTick } from '../src/services/MockSnapshotProvider';
import {
  computeMultiStageDetectionState,
  DETECTION_STAGES
} from '../src/simulation/MultiStageDetectionEngine';

describe('MultiStageDetectionEngine (Phase 9.6.2)', () => {
  it('progresses deterministically through all 13 detection stages from Normal to QnxTakeover', () => {
    const expectedStages = DETECTION_STAGES.map((s) => s.id);
    const observed = new Set<string>();

    for (let t = 0; t <= 16; t += 1) {
      const snap = buildSimulatedSnapshotAtTick(t);
      const state = computeMultiStageDetectionState(snap);
      observed.add(state.stage);
    }

    for (const stageId of expectedStages) {
      expect(observed.has(stageId)).toBe(true);
    }
  });

  it('activates sensor reactions, false-alarm rejection, alarm, and QNX takeover at expected ticks', () => {
    const normal = computeMultiStageDetectionState(buildSimulatedSnapshotAtTick(0));
    expect(normal.stage).toBe('Normal');
    expect(normal.alarmActive).toBe(false);
    expect(normal.qnxTakeoverActive).toBe(false);
    expect(normal.timelineEvents).toHaveLength(1);

    const crossVal = computeMultiStageDetectionState(buildSimulatedSnapshotAtTick(7));
    expect(crossVal.stage).toBe('CrossValidation');
    expect(crossVal.sensorReactions[1001]?.reaction).toBe('CrossValidated');
    expect(crossVal.sensorReactions[1002]?.reaction).toBe('CrossValidated');
    expect(crossVal.falseAlarmRejected).toBe(false);

    const qnx = computeMultiStageDetectionState(buildSimulatedSnapshotAtTick(15));
    expect(qnx.stage).toBe('QnxTakeover');
    expect(qnx.falseAlarmRejected).toBe(true);
    expect(qnx.alarmActive).toBe(true);
    expect(qnx.emergencyMode).toBe(true);
    expect(qnx.qnxTakeoverActive).toBe(true);
    expect(qnx.aiConfidencePct).toBe(99);
    expect(qnx.timelineEvents).toHaveLength(13);
  });
});
