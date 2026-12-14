import { formatTextForHumanSpeech } from '../VoiceNarrationService';
import { CloudTtsAudioPlayer } from './CloudTtsAudioPlayer';
import type { NarrationPlaybackRequest, VoiceProviderAdapter } from './types';

export interface CloudVoiceConfig {
  openaiApiKey?: string;
  elevenLabsApiKey?: string;
  elevenLabsVoiceId?: string;
  azureSpeechKey?: string;
  azureSpeechRegion?: string;
  googleTtsApiKey?: string;
}

const runtimeConfig: CloudVoiceConfig = {};

export function configureVoiceProviders(config: CloudVoiceConfig): void {
  Object.assign(runtimeConfig, config);
}

function getEnv(key: string): string | undefined {
  const env = (import.meta as ImportMeta & { env?: Record<string, string | undefined> }).env;
  return env?.[key] || undefined;
}

export class OpenAiTtsProvider implements VoiceProviderAdapter {
  readonly id = 'openai' as const;
  readonly label = 'OpenAI Neural TTS (onyx/alloy)';
  readonly priority = 10;
  private readonly player = new CloudTtsAudioPlayer('openai');

  private getKey(): string | undefined {
    return runtimeConfig.openaiApiKey ?? getEnv('VITE_OPENAI_API_KEY');
  }

  isAvailable(): boolean {
    return Boolean(this.getKey()) && typeof fetch === 'function' && typeof Audio !== 'undefined';
  }

  async warmUp(): Promise<void> {
    // Configuration and audio element readiness check
  }

  async speakSequence(request: NarrationPlaybackRequest): Promise<boolean> {
    const apiKey = this.getKey();
    if (!apiKey) return false;
    return this.player.playSequence(
      request,
      'gpt-4o-mini-tts:onyx',
      async (sentence, rate, sig) => {
        const res = await fetch('https://api.openai.com/v1/audio/speech', {
          method: 'POST',
          signal: sig,
          headers: {
            Authorization: `Bearer ${apiKey}`,
            'Content-Type': 'application/json'
          },
          body: JSON.stringify({
            model: 'gpt-4o-mini-tts',
            voice: 'onyx',
            input: formatTextForHumanSpeech(sentence),
            speed: Math.max(0.8, Math.min(1.8, rate)),
            response_format: 'mp3'
          })
        });
        return res.ok ? await res.blob() : null;
      }
    );
  }

  pause(): void {
    this.player.pause();
  }
  resume(): void {
    this.player.resume();
  }
  stop(): void {
    this.player.stop();
  }
}

export class ElevenLabsTtsProvider implements VoiceProviderAdapter {
  readonly id = 'elevenlabs' as const;
  readonly label = 'ElevenLabs Turbo v2.5';
  readonly priority = 20;
  private readonly player = new CloudTtsAudioPlayer('elevenlabs');

  private getKey(): string | undefined {
    return runtimeConfig.elevenLabsApiKey ?? getEnv('VITE_ELEVENLABS_API_KEY');
  }

  isAvailable(): boolean {
    return Boolean(this.getKey()) && typeof fetch === 'function' && typeof Audio !== 'undefined';
  }

  async warmUp(): Promise<void> {
    // Readiness check
  }

  async speakSequence(request: NarrationPlaybackRequest): Promise<boolean> {
    const apiKey = this.getKey();
    if (!apiKey) return false;
    const voiceId =
      runtimeConfig.elevenLabsVoiceId ??
      getEnv('VITE_ELEVENLABS_VOICE_ID') ??
      'pNInz6obpgDQGcFmaJgB';
    return this.player.playSequence(
      request,
      `eleven_turbo_v2_5:${voiceId}`,
      async (sentence, _r, sig) => {
        const res = await fetch(`https://api.elevenlabs.io/v1/text-to-speech/${voiceId}/stream`, {
          method: 'POST',
          signal: sig,
          headers: {
            'xi-api-key': apiKey,
            'Content-Type': 'application/json'
          },
          body: JSON.stringify({
            text: formatTextForHumanSpeech(sentence),
            model_id: 'eleven_turbo_v2_5',
            voice_settings: { stability: 0.55, similarity_boost: 0.78 }
          })
        });
        return res.ok ? await res.blob() : null;
      }
    );
  }

  pause(): void {
    this.player.pause();
  }
  resume(): void {
    this.player.resume();
  }
  stop(): void {
    this.player.stop();
  }
}

export class AzureNeuralTtsProvider implements VoiceProviderAdapter {
  readonly id = 'azure' as const;
  readonly label = 'Azure Neural Speech';
  readonly priority = 30;
  private readonly player = new CloudTtsAudioPlayer('azure');

  private getCreds(): { key: string; region: string } | null {
    const key = runtimeConfig.azureSpeechKey ?? getEnv('VITE_AZURE_SPEECH_KEY');
    const region = runtimeConfig.azureSpeechRegion ?? getEnv('VITE_AZURE_SPEECH_REGION');
    return key && region ? { key, region } : null;
  }

  isAvailable(): boolean {
    return Boolean(this.getCreds()) && typeof fetch === 'function' && typeof Audio !== 'undefined';
  }

  async warmUp(): Promise<void> {
    // Readiness check
  }

  async speakSequence(request: NarrationPlaybackRequest): Promise<boolean> {
    const creds = this.getCreds();
    if (!creds) return false;
    return this.player.playSequence(
      request,
      'en-US-AndrewMultilingualNeural',
      async (sentence, rate, sig) => {
        const pct = Math.round((Math.max(0.8, Math.min(1.6, rate)) - 1) * 100);
        const ssml = `<speak version="1.0" xml:lang="en-US"><voice name="en-US-AndrewMultilingualNeural"><prosody rate="${pct >= 0 ? `+${pct}%` : `${pct}%`}">${formatTextForHumanSpeech(sentence)}</prosody></voice></speak>`;
        const res = await fetch(
          `https://${creds.region}.tts.speech.microsoft.com/cognitiveservices/v1`,
          {
            method: 'POST',
            signal: sig,
            headers: {
              'Ocp-Apim-Subscription-Key': creds.key,
              'Content-Type': 'application/ssml+xml',
              'X-Microsoft-OutputFormat': 'audio-24khz-48kbitrate-mono-mp3'
            },
            body: ssml
          }
        );
        return res.ok ? await res.blob() : null;
      }
    );
  }

  pause(): void {
    this.player.pause();
  }
  resume(): void {
    this.player.resume();
  }
  stop(): void {
    this.player.stop();
  }
}

export class GoogleNeuralTtsProvider implements VoiceProviderAdapter {
  readonly id = 'google' as const;
  readonly label = 'Google Cloud Neural2 TTS';
  readonly priority = 40;
  private readonly player = new CloudTtsAudioPlayer('google');

  private getKey(): string | undefined {
    return runtimeConfig.googleTtsApiKey ?? getEnv('VITE_GOOGLE_TTS_API_KEY');
  }

  isAvailable(): boolean {
    return Boolean(this.getKey()) && typeof fetch === 'function' && typeof Audio !== 'undefined';
  }

  async warmUp(): Promise<void> {
    // Readiness check
  }

  async speakSequence(request: NarrationPlaybackRequest): Promise<boolean> {
    const apiKey = this.getKey();
    if (!apiKey) return false;
    return this.player.playSequence(request, 'en-US-Neural2-D', async (sentence, rate, sig) => {
      const res = await fetch(
        `https://texttospeech.googleapis.com/v1/text:synthesize?key=${encodeURIComponent(apiKey)}`,
        {
          method: 'POST',
          signal: sig,
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({
            input: { text: formatTextForHumanSpeech(sentence) },
            voice: { languageCode: 'en-US', name: 'en-US-Neural2-D' },
            audioConfig: { audioEncoding: 'MP3', speakingRate: Math.max(0.8, Math.min(1.8, rate)) }
          })
        }
      );
      if (!res.ok) return null;
      const json = (await res.json()) as { audioContent?: string };
      if (!json.audioContent) return null;
      const bytes = Uint8Array.from(atob(json.audioContent), (c) => c.charCodeAt(0));
      return new Blob([bytes], { type: 'audio/mp3' });
    });
  }

  pause(): void {
    this.player.pause();
  }
  resume(): void {
    this.player.resume();
  }
  stop(): void {
    this.player.stop();
  }
}
