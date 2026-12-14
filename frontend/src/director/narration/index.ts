import { BrowserTtsProvider } from './BrowserTtsProvider';
import {
  AzureNeuralTtsProvider,
  ElevenLabsTtsProvider,
  GoogleNeuralTtsProvider,
  OpenAiTtsProvider
} from './CloudVoiceProviders';
import { NarrationEngine } from './NarrationEngine';

export * from './types';
export { BrowserTtsProvider } from './BrowserTtsProvider';
export { resolveVoiceDirection, type VoiceDirectionProfile } from './VoiceDirection';
export {
  AzureNeuralTtsProvider,
  configureVoiceProviders,
  ElevenLabsTtsProvider,
  GoogleNeuralTtsProvider,
  OpenAiTtsProvider,
  type CloudVoiceConfig
} from './CloudVoiceProviders';
export { NarrationEngine } from './NarrationEngine';

export const narrationEngine = new NarrationEngine();
narrationEngine.registerProvider(new OpenAiTtsProvider());
narrationEngine.registerProvider(new ElevenLabsTtsProvider());
narrationEngine.registerProvider(new AzureNeuralTtsProvider());
narrationEngine.registerProvider(new GoogleNeuralTtsProvider());
narrationEngine.registerProvider(new BrowserTtsProvider());
