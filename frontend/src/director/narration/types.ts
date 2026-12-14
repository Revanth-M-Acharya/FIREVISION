export type VoiceProviderId = 'openai' | 'elevenlabs' | 'azure' | 'google' | 'browser' | 'offline';

export type NarrationTone = 'calm' | 'alert' | 'critical' | 'relief' | 'recovery';

export interface VoiceModelInfo {
  readonly id: string;
  readonly label: string;
  readonly provider: VoiceProviderId;
  readonly locale: string;
  readonly naturalQualityScore: number;
}

export interface NarrationCallbacks {
  readonly onStart?: () => void;
  readonly onEnd?: () => void;
  readonly onSentenceStart?: (sentenceIndex: number) => void;
  readonly onBoundary?: (charIndex: number) => void;
  readonly onLatencyMs?: (latencyMs: number, provider: VoiceProviderId) => void;
  readonly onProviderFallback?: (
    from: VoiceProviderId,
    to: VoiceProviderId,
    reason: string
  ) => void;
}

export interface NarrationPlaybackRequest {
  readonly sentences: readonly string[];
  readonly rate: number;
  readonly tone?: NarrationTone;
  readonly pitch?: number;
  readonly pauseGapMs?: number;
  readonly preferredProvider?: VoiceProviderId;
  readonly callbacks?: NarrationCallbacks;
}

export interface VoiceProviderAdapter {
  readonly id: VoiceProviderId;
  readonly label: string;
  readonly priority: number;
  isAvailable(): boolean;
  warmUp(): Promise<void>;
  speakSequence(request: NarrationPlaybackRequest): Promise<boolean>;
  pause(): void;
  resume(): void;
  stop(): void;
}
