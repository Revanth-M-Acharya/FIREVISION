import { BrowserTtsProvider } from './BrowserTtsProvider';
import { NarrationEngine } from './NarrationEngine';

export * from './types';
export { BrowserTtsProvider } from './BrowserTtsProvider';
export { NarrationEngine } from './NarrationEngine';

export const narrationEngine = new NarrationEngine();
narrationEngine.registerProvider(new BrowserTtsProvider());
