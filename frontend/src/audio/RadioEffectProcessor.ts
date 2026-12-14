import type { VoiceProfileSpec } from './VoiceProfiles';

export interface BuiltRadioChain {
  readonly input: GainNode;
  readonly output: GainNode;
  dispose: () => void;
}

function makeSoftClipCurve(drive: number): Float32Array {
  const samples = 256;
  const curve = new Float32Array(samples);
  const k = Math.max(0, drive);
  for (let i = 0; i < samples; i++) {
    const x = (i * 2) / samples - 1;
    curve[i] = k === 0 ? x : ((3 + k) * x * 20 * (Math.PI / 180)) / (Math.PI + k * Math.abs(x));
  }
  return curve;
}

export function buildRadioEffectChain(
  ctx: AudioContext,
  profile: VoiceProfileSpec,
  destination: AudioNode
): BuiltRadioChain {
  const input = ctx.createGain();
  const output = ctx.createGain();

  const hp = ctx.createBiquadFilter();
  hp.type = 'highpass';
  hp.frequency.value = profile.highpassHz;

  const bp = ctx.createBiquadFilter();
  bp.type = 'bandpass';
  bp.frequency.value = profile.bandpassHz;
  bp.Q.value = profile.radioFiltered ? 1.15 : 0.5;

  const lp = ctx.createBiquadFilter();
  lp.type = 'lowpass';
  lp.frequency.value = profile.lowpassHz;

  const shaper = ctx.createWaveShaper();
  shaper.curve = makeSoftClipCurve(profile.distortionDrive);

  const compressor = ctx.createDynamicsCompressor();
  compressor.threshold.value = profile.radioFiltered ? -24 : -16;
  compressor.knee.value = 18;
  compressor.ratio.value = profile.radioFiltered ? 8 : 3;
  compressor.attack.value = 0.004;
  compressor.release.value = 0.14;

  input.connect(hp);
  hp.connect(bp);
  bp.connect(lp);
  lp.connect(shaper);
  shaper.connect(compressor);
  compressor.connect(output);

  let delayNode: DelayNode | null = null;
  let feedbackGain: GainNode | null = null;
  if (profile.echoDelayS > 0 && profile.echoFeedback > 0) {
    delayNode = ctx.createDelay(1.0);
    delayNode.delayTime.value = profile.echoDelayS;
    feedbackGain = ctx.createGain();
    feedbackGain.gain.value = profile.echoFeedback;
    compressor.connect(delayNode);
    delayNode.connect(feedbackGain);
    feedbackGain.connect(delayNode);
    delayNode.connect(output);
  }

  output.connect(destination);

  return {
    input,
    output,
    dispose: () => {
      try {
        input.disconnect();
        hp.disconnect();
        bp.disconnect();
        lp.disconnect();
        shaper.disconnect();
        compressor.disconnect();
        delayNode?.disconnect();
        feedbackGain?.disconnect();
        output.disconnect();
      } catch {
        // Safe cleanup in closed/mock contexts
      }
    }
  };
}

export function playRadioMarkerTone(
  ctx: AudioContext,
  freqHz: number,
  durationS: number,
  gainVal: number,
  destination: AudioNode
): void {
  try {
    const osc = ctx.createOscillator();
    const g = ctx.createGain();
    osc.type = 'sine';
    osc.frequency.setValueAtTime(freqHz, ctx.currentTime);
    g.gain.setValueAtTime(gainVal, ctx.currentTime);
    g.gain.exponentialRampToValueAtTime(0.0001, ctx.currentTime + durationS);
    osc.connect(g);
    g.connect(destination);
    osc.start(ctx.currentTime);
    osc.stop(ctx.currentTime + durationS + 0.01);
  } catch {
    // Graceful no-op
  }
}
