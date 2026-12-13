import * as THREE from 'three';

/**
 * Generates a subtle procedural grid DataTexture for tactical floor plates.
 * Zero external image/texture assets are imported or downloaded.
 */
export function createProceduralFloorGridTexture(): THREE.DataTexture {
  const size = 64;
  const data = new Uint8Array(size * size * 4);
  for (let y = 0; y < size; y += 1) {
    for (let x = 0; x < size; x += 1) {
      const idx = (y * size + x) * 4;
      const isEdge = x === 0 || y === 0;
      data[idx] = isEdge ? 68 : 26;
      data[idx + 1] = isEdge ? 82 : 34;
      data[idx + 2] = isEdge ? 102 : 44;
      data[idx + 3] = 255;
    }
  }
  const tex = new THREE.DataTexture(data, size, size, THREE.RGBAFormat);
  tex.wrapS = THREE.RepeatWrapping;
  tex.wrapT = THREE.RepeatWrapping;
  tex.repeat.set(15, 10);
  tex.needsUpdate = true;
  return tex;
}
