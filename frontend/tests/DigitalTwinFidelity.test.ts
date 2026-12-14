import { describe, expect, it } from 'vitest';
import { generateScenarioArchive } from '../src/services/MockSnapshotProvider';
import { easeInOutCubic, evaluateCameraChoreography } from '../src/three/camera/CameraDirector';
import { evaluateDynamicLighting } from '../src/three/effects/DynamicLightingDirector';
import { evaluateEnvironmentalAnimations } from '../src/three/effects/EnvironmentalAnimationEngine';
import { evaluateVisualEventDirector } from '../src/three/effects/VisualEventDirector';
import { evaluateFireVisualStates } from '../src/three/particles/FirePropagationRenderer';
import { evaluateGasVisualStates } from '../src/three/particles/GasPropagationRenderer';
import { evaluateParticleBudget } from '../src/three/particles/ParticleEffectsEngine';
import { evaluateSmokeVisualStates } from '../src/three/particles/SmokePropagationRenderer';
import { evaluateResponderKinematics } from '../src/three/renderers/ResponderAnimationEngine';
import { evaluateEmergencyVehicles } from '../src/three/renderers/VehicleMovementEngine';

describe('Phase 13.4 — Digital Twin Fidelity & Cinematic Visual Simulation', () => {
  it('evaluates VisualEventDirector, CameraDirector, and DynamicLightingDirector deterministically', () => {
    const snapshot = generateScenarioArchive(25)[16]!;
    const expEvent = evaluateVisualEventDirector('explosion', 3, 0.25, snapshot);
    expect(expEvent.activeEvent).toBe('Explosion');
    expect(expEvent.cameraShakeAmplitude).toBeGreaterThan(0);

    expect(easeInOutCubic(0)).toBe(0);
    expect(easeInOutCubic(1)).toBe(1);
    const cam = evaluateCameraChoreography(12.5, 'CloseUp', 0.5, expEvent);
    expect(cam.shakeOffset.some((v) => v !== 0)).toBe(true);

    const outageLighting = evaluateDynamicLighting('electrical-fire', 4, 15, 2, 0.5, expEvent);
    expect(outageLighting.powerOutageActive).toBe(true);
    expect(outageLighting.helmetLightIntensity).toBeGreaterThan(1);

    const recoveredLighting = evaluateDynamicLighting('electrical-fire', 8, 30, 0, 0.1, expEvent);
    expect(recoveredLighting.generatorRecovered).toBe(true);
  });

  it('evaluates Fire, Smoke, Gas propagation, Particle LOD budgets, and Environmental animations', () => {
    const snapshot = generateScenarioArchive(25)[16]!;
    const expEvent = evaluateVisualEventDirector('battery-lab-fire', 5, 0.4, snapshot);

    const activeFires = evaluateFireVisualStates(snapshot.fires, 5, 16, false);
    const suppressedFires = evaluateFireVisualStates(snapshot.fires, 8, 16, true);
    if (activeFires.length > 0 && suppressedFires.length > 0) {
      expect(suppressedFires[0]!.flameHeightM).toBeLessThan(activeFires[0]!.flameHeightM);
      expect(suppressedFires[0]!.suppressed).toBe(true);
    }

    const rawSmoke = evaluateSmokeVisualStates(snapshot.smoke, 4, false, false);
    const ventedSmoke = evaluateSmokeVisualStates(snapshot.smoke, 4, true, true);
    if (rawSmoke.length > 0 && ventedSmoke.length > 0) {
      expect(ventedSmoke[0]!.opacity).toBeLessThanOrEqual(rawSmoke[0]!.opacity);
    }

    const toxicGas = evaluateGasVisualStates(snapshot.gasClouds, 'chemical-leak', 4, false);
    if (toxicGas.length > 0) {
      expect(toxicGas[0]!.kind).toBe('Toxic');
    }

    const highLod = evaluateParticleBudget(60, false, true, 'battery-lab-fire', expEvent);
    const lowLod = evaluateParticleBudget(24, true, true, 'battery-lab-fire', expEvent);
    expect(highLod.lodTier).toBe('HIGH');
    expect(lowLod.lodTier).toBe('LOW');
    expect(lowLod.maxParticlesTotal).toBeLessThan(highLod.maxParticlesTotal);

    const env = evaluateEnvironmentalAnimations(6, 22, snapshot);
    expect(env.fireDoorLocked).toBe(true);
    expect(env.damperAngleRad).toBeGreaterThan(1);
    expect(env.elevatorParkedGround).toBe(true);
  });

  it('evaluates smooth Responder kinematics and Emergency Vehicle arrival physics', () => {
    const snapshot = generateScenarioArchive(25)[16]!;
    const ff = snapshot.firefighters[0]!;
    const kin = evaluateResponderKinematics({ ...ff, state: 'InteriorAttack' }, 0, 14.5, 0.2);
    expect(kin.pose).toBe('DeployingHose');
    expect(kin.armRaiseRad).toBeGreaterThan(0.5);

    const vehiclesPre = evaluateEmergencyVehicles(1, 0.5, 5);
    expect(vehiclesPre).toHaveLength(0);

    const vehiclesArriving = evaluateEmergencyVehicles(3, 0.7, 18);
    expect(vehiclesArriving).toHaveLength(3);
    expect(vehiclesArriving[0]!.braking).toBe(true);
    expect(vehiclesArriving.map((v) => v.kind)).toEqual([
      'FireEngine',
      'Ambulance',
      'PoliceCruiser'
    ]);
  });
});
