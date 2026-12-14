import { describe, expect, it } from 'vitest';
import { createProceduralFloorGridTexture } from '../src/assets/proceduralTextures';
import { createFireShaderMaterial } from '../src/materials/fireShader';
import { createGasShaderMaterial } from '../src/materials/gasShader';
import { createHeatMapShaderMaterial } from '../src/materials/heatMapShader';
import { createSmokeShaderMaterial } from '../src/materials/smokeShader';
import {
  computeSuppressionVisualState,
  computeVehicleChoreography
} from '../src/three/renderers/EventCinematics';
import {
  buildExtrudedRoomPerimeterGeometry,
  buildPolygonShapeGeometry,
  buildRouteTubeGeometry,
  buildSeededParticleBuffer
} from '../src/three/geometryPool';

describe('Procedural Three.js Geometries and Shaders', () => {
  it('generates procedural room, route, and particle geometries without external assets', () => {
    const poly = [
      { x: 0, y: 0 },
      { x: 10, y: 0 },
      { x: 10, y: 8 },
      { x: 0, y: 8 }
    ];
    const floorShape = buildPolygonShapeGeometry(poly);
    const wallExtrude = buildExtrudedRoomPerimeterGeometry(poly, 3.2);
    const tube = buildRouteTubeGeometry([
      { x: 0, y: 0, z: 0 },
      { x: 5, y: 0, z: 5 },
      { x: 10, y: 0, z: 5 }
    ]);
    const particles = buildSeededParticleBuffer(64, 3.0, 1.0, 42);
    const gridTex = createProceduralFloorGridTexture();

    expect(floorShape.attributes.position?.count).toBeGreaterThan(0);
    expect(wallExtrude.attributes.position?.count).toBeGreaterThan(0);
    floorShape.computeBoundingBox();
    wallExtrude.computeBoundingBox();
    expect(floorShape.boundingBox?.min.z).toBeGreaterThanOrEqual(-0.001);
    expect(floorShape.boundingBox?.max.z).toBeGreaterThan(7.9);
    expect(wallExtrude.boundingBox?.min.z).toBeGreaterThanOrEqual(-0.001);
    expect(wallExtrude.boundingBox?.max.z).toBeGreaterThan(7.9);
    expect(tube.attributes.position?.count).toBeGreaterThan(0);
    expect(particles.attributes.position?.count).toBe(64);
    expect(gridTex.image.width).toBe(64);

    floorShape.dispose();
    wallExtrude.dispose();
    tube.dispose();
    particles.dispose();
    gridTex.dispose();
  });

  it('constructs procedural GLSL shader materials for fire, smoke, heat, and gas', () => {
    const fire = createFireShaderMaterial(0.8);
    const smoke = createSmokeShaderMaterial(0.6);
    const heat = createHeatMapShaderMaterial(0.75);
    const gas = createGasShaderMaterial(0.5);

    expect(fire.uniforms.uIntensity?.value).toBe(0.8);
    expect(smoke.uniforms.uOpacity?.value).toBe(0.6);
    expect(heat.uniforms.uHeat?.value).toBe(0.75);
    expect(gas.uniforms.uDensity?.value).toBe(0.5);

    fire.dispose();
    smoke.dispose();
    heat.dispose();
    gas.dispose();
  });

  it('choreographs fire engine and ambulance arrival, parking, pump, hose, and medical handover (Phase 11.8)', () => {
    const fp = { x: 0, y: 0, widthM: 140, heightM: 84 };
    const enRoute = computeVehicleChoreography(10, fp);
    const reverse = computeVehicleChoreography(24, fp);
    const deployed = computeVehicleChoreography(29, fp);
    const handover = computeVehicleChoreography(33, fp);

    expect(enRoute.stageLabel).toBe('EnRoute');
    expect(enRoute.fireEngine.hoseDeployedRatio).toBe(0);
    expect(reverse.stageLabel).toBe('ReversingAndParking');
    expect(deployed.stageLabel).toBe('DeployedAndPumping');
    expect(deployed.fireEngine.pumpActive).toBe(true);
    expect(deployed.fireEngine.hoseDeployedRatio).toBe(1);
    expect(handover.stageLabel).toBe('MedicalHandover');
    expect(deployed.fireEngine.position[0]).toBe(24);
    expect(deployed.ambulance.position[0]).toBe(116);
  });

  it('drives multi-stage suppression visuals: water jets, steam, cooling, flame shrinking, and extinguished state (Phase 11.9)', () => {
    const pre = computeSuppressionVisualState(20);
    const active = computeSuppressionVisualState(31);
    const done = computeSuppressionVisualState(37);

    expect(pre.waterSprayIntensity).toBe(0);
    expect(pre.extinguished).toBe(false);
    expect(active.waterSprayIntensity).toBeGreaterThan(0.5);
    expect(active.steamIntensity).toBeGreaterThan(0.5);
    expect(done.coolingRatio).toBe(1);
    expect(done.flameScale).toBeLessThan(0.2);
    expect(done.smokeReductionFactor).toBeLessThan(0.25);
    expect(done.extinguished).toBe(true);
  });
});
