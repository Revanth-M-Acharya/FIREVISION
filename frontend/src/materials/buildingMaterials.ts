import * as THREE from 'three';
import {
  createConcreteMicroBumpTexture,
  createProceduralFloorGridTexture
} from '../assets/proceduralTextures';

let cachedMaterials: {
  readonly floorDefault: THREE.MeshStandardMaterial;
  readonly floorSelected: THREE.MeshStandardMaterial;
  readonly wallDefault: THREE.MeshStandardMaterial;
  readonly roomHighlighted: THREE.MeshStandardMaterial;
  readonly corridorMat: THREE.MeshStandardMaterial;
  readonly stairMat: THREE.MeshStandardMaterial;
  readonly steelRailingMat: THREE.MeshStandardMaterial;
  readonly columnMat: THREE.MeshStandardMaterial;
  readonly elevatorMat: THREE.MeshStandardMaterial;
  readonly exitSafeMat: THREE.MeshStandardMaterial;
  readonly exitBlockedMat: THREE.MeshStandardMaterial;
  readonly windowGlassMat: THREE.MeshPhysicalMaterial;
  readonly windowBreachedMat: THREE.MeshStandardMaterial;
  readonly doorFireMat: THREE.MeshStandardMaterial;
  readonly doorOpenMat: THREE.MeshStandardMaterial;
  readonly portalBeamMat: THREE.MeshStandardMaterial;
  readonly epoxyHallMat: THREE.MeshStandardMaterial;
  readonly catwalkMat: THREE.MeshStandardMaterial;
  readonly glassPartitionMat: THREE.MeshPhysicalMaterial;
  readonly industrialPipeMat: THREE.MeshStandardMaterial;
  readonly safetyYellowMat: THREE.MeshStandardMaterial;
  readonly edgeOutlineMat: THREE.LineBasicMaterial;
  readonly floorGhostMat: THREE.MeshPhysicalMaterial;
  readonly wallGhostMat: THREE.MeshStandardMaterial;
} | null = null;

export function getSharedBuildingMaterials() {
  if (cachedMaterials) {
    return cachedMaterials;
  }
  const gridTex = createProceduralFloorGridTexture();
  const bumpTex = createConcreteMicroBumpTexture();

  cachedMaterials = {
    floorDefault: new THREE.MeshStandardMaterial({
      color: '#232834',
      map: gridTex,
      bumpMap: bumpTex,
      bumpScale: 0.02,
      roughness: 0.78,
      metalness: 0.18,
      transparent: true,
      opacity: 0.94
    }),
    floorSelected: new THREE.MeshStandardMaterial({
      color: '#2d3444',
      map: gridTex,
      bumpMap: bumpTex,
      bumpScale: 0.02,
      roughness: 0.62,
      metalness: 0.25,
      emissive: '#451212',
      emissiveIntensity: 0.3,
      transparent: true,
      opacity: 0.98
    }),
    wallDefault: new THREE.MeshStandardMaterial({
      color: '#2c323e',
      bumpMap: bumpTex,
      bumpScale: 0.015,
      roughness: 0.72,
      metalness: 0.2,
      transparent: true,
      opacity: 0.46
    }),
    roomHighlighted: new THREE.MeshStandardMaterial({
      color: '#D97706',
      roughness: 0.48,
      metalness: 0.28,
      emissive: '#B45309',
      emissiveIntensity: 0.34,
      transparent: true,
      opacity: 0.38,
      depthWrite: false,
      polygonOffset: true,
      polygonOffsetFactor: -1,
      polygonOffsetUnits: -1
    }),
    corridorMat: new THREE.MeshStandardMaterial({
      color: '#1c2028',
      roughness: 0.88,
      metalness: 0.12,
      transparent: true,
      opacity: 0.82,
      polygonOffset: true,
      polygonOffsetFactor: -1,
      polygonOffsetUnits: -1
    }),
    stairMat: new THREE.MeshStandardMaterial({
      color: '#464d59',
      bumpMap: bumpTex,
      bumpScale: 0.018,
      roughness: 0.62,
      metalness: 0.35
    }),
    steelRailingMat: new THREE.MeshStandardMaterial({
      color: '#94a3b8',
      roughness: 0.28,
      metalness: 0.86
    }),
    columnMat: new THREE.MeshStandardMaterial({
      color: '#323946',
      bumpMap: bumpTex,
      bumpScale: 0.015,
      roughness: 0.75,
      metalness: 0.22
    }),
    elevatorMat: new THREE.MeshStandardMaterial({
      color: '#343b48',
      roughness: 0.35,
      metalness: 0.68,
      transparent: true,
      opacity: 0.72
    }),
    exitSafeMat: new THREE.MeshStandardMaterial({
      color: '#2E8B57',
      emissive: '#1e5f3b',
      emissiveIntensity: 0.75,
      roughness: 0.35
    }),
    exitBlockedMat: new THREE.MeshStandardMaterial({
      color: '#DC2626',
      emissive: '#991b1b',
      emissiveIntensity: 0.85,
      roughness: 0.35
    }),
    windowGlassMat: new THREE.MeshPhysicalMaterial({
      color: '#64748b',
      transparent: true,
      opacity: 0.36,
      roughness: 0.06,
      metalness: 0.1,
      ior: 1.52,
      transmission: 0.42,
      thickness: 0.14,
      reflectivity: 0.92,
      clearcoat: 1.0,
      clearcoatRoughness: 0.06
    }),
    windowBreachedMat: new THREE.MeshStandardMaterial({
      color: '#F59E0B',
      emissive: '#DC2626',
      emissiveIntensity: 0.6,
      transparent: true,
      opacity: 0.74
    }),
    doorFireMat: new THREE.MeshStandardMaterial({
      color: '#8f2424',
      roughness: 0.55,
      metalness: 0.25
    }),
    doorOpenMat: new THREE.MeshStandardMaterial({
      color: '#3d7055',
      roughness: 0.6,
      metalness: 0.15
    }),
    portalBeamMat: new THREE.MeshStandardMaterial({
      color: '#39414e',
      bumpMap: bumpTex,
      bumpScale: 0.012,
      roughness: 0.44,
      metalness: 0.72
    }),
    epoxyHallMat: new THREE.MeshStandardMaterial({
      color: '#252c38',
      roughness: 0.36,
      metalness: 0.24,
      transparent: true,
      opacity: 0.88,
      polygonOffset: true,
      polygonOffsetFactor: -1,
      polygonOffsetUnits: -1
    }),
    catwalkMat: new THREE.MeshStandardMaterial({
      color: '#4b5563',
      roughness: 0.42,
      metalness: 0.82
    }),
    glassPartitionMat: new THREE.MeshPhysicalMaterial({
      color: '#94a3b8',
      transparent: true,
      opacity: 0.28,
      roughness: 0.08,
      metalness: 0.15,
      ior: 1.5,
      transmission: 0.35,
      thickness: 0.08,
      clearcoat: 1.0
    }),
    industrialPipeMat: new THREE.MeshStandardMaterial({
      color: '#64748b',
      roughness: 0.32,
      metalness: 0.84
    }),
    safetyYellowMat: new THREE.MeshStandardMaterial({
      color: '#eab308',
      roughness: 0.42,
      metalness: 0.22
    }),
    edgeOutlineMat: new THREE.LineBasicMaterial({
      color: '#475569',
      transparent: true,
      opacity: 0.55
    }),
    floorGhostMat: new THREE.MeshPhysicalMaterial({
      color: '#1e293b',
      roughness: 0.22,
      metalness: 0.1,
      transmission: 0.35,
      transparent: true,
      opacity: 0.2,
      depthWrite: false
    }),
    wallGhostMat: new THREE.MeshStandardMaterial({
      color: '#334155',
      roughness: 0.4,
      transparent: true,
      opacity: 0.14,
      depthWrite: false
    })
  };
  return cachedMaterials;
}
