import * as THREE from 'three';
import { createProceduralFloorGridTexture } from '../assets/proceduralTextures';

let cachedMaterials: {
  readonly floorDefault: THREE.MeshStandardMaterial;
  readonly floorSelected: THREE.MeshStandardMaterial;
  readonly wallDefault: THREE.MeshStandardMaterial;
  readonly roomHighlighted: THREE.MeshStandardMaterial;
  readonly corridorMat: THREE.MeshStandardMaterial;
  readonly stairMat: THREE.MeshStandardMaterial;
  readonly elevatorMat: THREE.MeshStandardMaterial;
  readonly exitSafeMat: THREE.MeshStandardMaterial;
  readonly exitBlockedMat: THREE.MeshStandardMaterial;
  readonly windowGlassMat: THREE.MeshStandardMaterial;
  readonly windowBreachedMat: THREE.MeshStandardMaterial;
  readonly doorFireMat: THREE.MeshStandardMaterial;
  readonly doorOpenMat: THREE.MeshStandardMaterial;
  readonly edgeOutlineMat: THREE.LineBasicMaterial;
} | null = null;

export function getSharedBuildingMaterials() {
  if (cachedMaterials) {
    return cachedMaterials;
  }
  const gridTex = createProceduralFloorGridTexture();
  cachedMaterials = {
    floorDefault: new THREE.MeshStandardMaterial({
      color: '#12151b',
      map: gridTex,
      roughness: 0.86,
      metalness: 0.14,
      transparent: true,
      opacity: 0.92
    }),
    floorSelected: new THREE.MeshStandardMaterial({
      color: '#1b1f27',
      map: gridTex,
      roughness: 0.68,
      metalness: 0.22,
      emissive: '#3b0f0f',
      emissiveIntensity: 0.35,
      transparent: true,
      opacity: 0.96
    }),
    wallDefault: new THREE.MeshStandardMaterial({
      color: '#2d333f',
      roughness: 0.72,
      metalness: 0.18,
      transparent: true,
      opacity: 0.45
    }),
    roomHighlighted: new THREE.MeshStandardMaterial({
      color: '#D97706',
      roughness: 0.5,
      metalness: 0.25,
      emissive: '#D97706',
      emissiveIntensity: 0.32,
      transparent: true,
      opacity: 0.36
    }),
    corridorMat: new THREE.MeshStandardMaterial({
      color: '#1b2029',
      roughness: 0.9,
      transparent: true,
      opacity: 0.8
    }),
    stairMat: new THREE.MeshStandardMaterial({
      color: '#525866',
      roughness: 0.55,
      metalness: 0.32
    }),
    elevatorMat: new THREE.MeshStandardMaterial({
      color: '#343b48',
      roughness: 0.45,
      metalness: 0.42,
      transparent: true,
      opacity: 0.7
    }),
    exitSafeMat: new THREE.MeshStandardMaterial({
      color: '#2E8B57',
      emissive: '#1e5f3b',
      emissiveIntensity: 0.55
    }),
    exitBlockedMat: new THREE.MeshStandardMaterial({
      color: '#DC2626',
      emissive: '#991b1b',
      emissiveIntensity: 0.75
    }),
    windowGlassMat: new THREE.MeshStandardMaterial({
      color: '#475569',
      transparent: true,
      opacity: 0.28,
      roughness: 0.15,
      metalness: 0.45
    }),
    windowBreachedMat: new THREE.MeshStandardMaterial({
      color: '#FFB300',
      emissive: '#E53935',
      emissiveIntensity: 0.55,
      transparent: true,
      opacity: 0.72
    }),
    doorFireMat: new THREE.MeshStandardMaterial({
      color: '#c62828',
      roughness: 0.5
    }),
    doorOpenMat: new THREE.MeshStandardMaterial({
      color: '#43A047',
      transparent: true,
      opacity: 0.65
    }),
    edgeOutlineMat: new THREE.LineBasicMaterial({
      color: '#64748b',
      transparent: true,
      opacity: 0.55
    })
  };
  return cachedMaterials;
}
