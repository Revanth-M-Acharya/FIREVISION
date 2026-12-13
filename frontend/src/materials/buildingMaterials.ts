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
      color: '#1b222c',
      map: gridTex,
      roughness: 0.85,
      metalness: 0.12,
      transparent: true,
      opacity: 0.88
    }),
    floorSelected: new THREE.MeshStandardMaterial({
      color: '#22364d',
      map: gridTex,
      roughness: 0.7,
      metalness: 0.18,
      emissive: '#0c2340',
      emissiveIntensity: 0.45,
      transparent: true,
      opacity: 0.94
    }),
    wallDefault: new THREE.MeshStandardMaterial({
      color: '#344152',
      roughness: 0.75,
      metalness: 0.15,
      transparent: true,
      opacity: 0.42
    }),
    roomHighlighted: new THREE.MeshStandardMaterial({
      color: '#1976D2',
      roughness: 0.6,
      metalness: 0.2,
      emissive: '#1976D2',
      emissiveIntensity: 0.35,
      transparent: true,
      opacity: 0.38
    }),
    corridorMat: new THREE.MeshStandardMaterial({
      color: '#242f3d',
      roughness: 0.9,
      transparent: true,
      opacity: 0.75
    }),
    stairMat: new THREE.MeshStandardMaterial({
      color: '#4f6278',
      roughness: 0.6,
      metalness: 0.25
    }),
    elevatorMat: new THREE.MeshStandardMaterial({
      color: '#3a4a5e',
      roughness: 0.5,
      metalness: 0.35,
      transparent: true,
      opacity: 0.65
    }),
    exitSafeMat: new THREE.MeshStandardMaterial({
      color: '#43A047',
      emissive: '#2e7d32',
      emissiveIntensity: 0.6
    }),
    exitBlockedMat: new THREE.MeshStandardMaterial({
      color: '#E53935',
      emissive: '#b71c1c',
      emissiveIntensity: 0.7
    }),
    windowGlassMat: new THREE.MeshStandardMaterial({
      color: '#64b5f6',
      transparent: true,
      opacity: 0.38,
      roughness: 0.2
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
