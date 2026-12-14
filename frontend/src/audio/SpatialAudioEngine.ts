import type { SpatialAudioEmitter } from './BuildingAudioZones';

export class SpatialAudioEngine {
  private panners = new Map<string, PannerNode>();

  public updateListenerPosition(
    ctx: AudioContext | null,
    position: readonly [number, number, number]
  ): void {
    if (!ctx?.listener) return;
    try {
      const [x, y, z] = position;
      if ('positionX' in ctx.listener && ctx.listener.positionX) {
        ctx.listener.positionX.value = x;
        ctx.listener.positionY.value = y;
        ctx.listener.positionZ.value = z;
      }
    } catch {
      // Safe fallback in environments without full Web Audio Panner support
    }
  }

  public syncEmitters(
    ctx: AudioContext | null,
    destination: AudioNode | null,
    emitters: readonly SpatialAudioEmitter[],
    enabled: boolean
  ): void {
    if (!enabled || !ctx || !destination) {
      this.dispose();
      return;
    }

    const activeIds = new Set(emitters.map((e) => e.id));
    for (const [id, panner] of this.panners.entries()) {
      if (!activeIds.has(id)) {
        try {
          panner.disconnect();
        } catch {
          // Ignore
        }
        this.panners.delete(id);
      }
    }

    for (const emitter of emitters) {
      try {
        let panner = this.panners.get(emitter.id);
        if (!panner && typeof ctx.createPanner === 'function') {
          panner = ctx.createPanner();
          panner.panningModel = 'HRTF';
          panner.distanceModel = 'inverse';
          panner.refDistance = 8;
          panner.maxDistance = 120;
          panner.connect(destination);
          this.panners.set(emitter.id, panner);
        }
        if (panner) {
          const [x, y, z] = emitter.position;
          panner.positionX.value = x;
          panner.positionY.value = y;
          panner.positionZ.value = z;
        }
      } catch {
        // Safe no-op
      }
    }
  }

  public dispose(): void {
    for (const panner of this.panners.values()) {
      try {
        panner.disconnect();
      } catch {
        // Ignore
      }
    }
    this.panners.clear();
  }
}
