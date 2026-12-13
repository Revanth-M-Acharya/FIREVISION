import * as THREE from 'three';

/**
 * Generates deterministic procedural DataTextures (architectural tile grid,
 * concrete bump grain, and asphalt road markings) with zero external downloads.
 */
export function createProceduralFloorGridTexture(): THREE.DataTexture {
  const size = 64;
  const data = new Uint8Array(size * size * 4);
  for (let y = 0; y < size; y += 1) {
    for (let x = 0; x < size; x += 1) {
      const idx = (y * size + x) * 4;
      const isEdge = x === 0 || y === 0;
      const noise = ((x * 73856093) ^ (y * 19349663)) & 7;
      const base = isEdge ? 58 : 22 + (noise % 4);
      data[idx] = base;
      data[idx + 1] = isEdge ? 64 : 25 + (noise % 4);
      data[idx + 2] = isEdge ? 76 : 30 + (noise % 5);
      data[idx + 3] = 255;
    }
  }
  const tex = new THREE.DataTexture(data, size, size, THREE.RGBAFormat);
  tex.wrapS = THREE.RepeatWrapping;
  tex.wrapT = THREE.RepeatWrapping;
  tex.repeat.set(18, 12);
  tex.needsUpdate = true;
  return tex;
}

export function createConcreteMicroBumpTexture(): THREE.DataTexture {
  const size = 64;
  const data = new Uint8Array(size * size * 4);
  for (let y = 0; y < size; y += 1) {
    for (let x = 0; x < size; x += 1) {
      const idx = (y * size + x) * 4;
      const hash = (((x * 374761393 + y * 668265263) ^ 0x5bf03635) >>> 0) & 31;
      const val = 112 + hash;
      data[idx] = val;
      data[idx + 1] = val;
      data[idx + 2] = val;
      data[idx + 3] = 255;
    }
  }
  const tex = new THREE.DataTexture(data, size, size, THREE.RGBAFormat);
  tex.wrapS = THREE.RepeatWrapping;
  tex.wrapT = THREE.RepeatWrapping;
  tex.repeat.set(24, 16);
  tex.needsUpdate = true;
  return tex;
}

export function createAsphaltTexture(): THREE.DataTexture {
  const size = 64;
  const data = new Uint8Array(size * size * 4);
  for (let y = 0; y < size; y += 1) {
    for (let x = 0; x < size; x += 1) {
      const idx = (y * size + x) * 4;
      const grain = (((x * 918273 + y * 442191) ^ 0x9e3779b9) >>> 0) & 7;
      const val = 18 + grain;
      data[idx] = val;
      data[idx + 1] = val + 1;
      data[idx + 2] = val + 3;
      data[idx + 3] = 255;
    }
  }
  const tex = new THREE.DataTexture(data, size, size, THREE.RGBAFormat);
  tex.wrapS = THREE.RepeatWrapping;
  tex.wrapT = THREE.RepeatWrapping;
  tex.repeat.set(36, 8);
  tex.needsUpdate = true;
  return tex;
}
