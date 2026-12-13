import * as THREE from 'three';

export function createHeatMapShaderMaterial(normalizedHeat: number): THREE.ShaderMaterial {
  return new THREE.ShaderMaterial({
    transparent: true,
    depthWrite: false,
    side: THREE.DoubleSide,
    uniforms: {
      uHeat: { value: Math.max(0, Math.min(1, normalizedHeat)) },
      uTime: { value: 0 }
    },
    vertexShader: `
      varying vec2 vUv;
      void main() {
        vUv = uv;
        gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0);
      }
    `,
    fragmentShader: `
      varying vec2 vUv;
      uniform float uHeat;
      uniform float uTime;
      void main() {
        float dist = length(vUv - vec2(0.5)) * 1.85;
        float falloff = clamp(1.0 - dist, 0.0, 1.0);
        float wave = 0.94 + 0.06 * sin(uTime * 2.0 + dist * 6.0);
        float h = clamp(uHeat * falloff * wave, 0.0, 1.0);
        vec3 green = vec3(0.26, 0.63, 0.28);
        vec3 yellow = vec3(1.0, 0.70, 0.0);
        vec3 orange = vec3(0.98, 0.45, 0.08);
        vec3 red = vec3(0.90, 0.22, 0.21);
        vec3 col = mix(green, yellow, smoothstep(0.0, 0.35, h));
        col = mix(col, orange, smoothstep(0.35, 0.68, h));
        col = mix(col, red, smoothstep(0.68, 1.0, h));
        float alpha = smoothstep(0.05, 0.9, falloff) * (0.18 + 0.44 * uHeat);
        gl_FragColor = vec4(col, alpha);
      }
    `
  });
}
