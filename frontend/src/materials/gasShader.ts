import * as THREE from 'three';

export function createGasShaderMaterial(density: number): THREE.ShaderMaterial {
  return new THREE.ShaderMaterial({
    transparent: true,
    depthWrite: false,
    uniforms: {
      uTime: { value: 0 },
      uDensity: { value: Math.max(0, Math.min(1, density)) }
    },
    vertexShader: `
      attribute float aSeed;
      varying float vSeed;
      uniform float uTime;
      void main() {
        vSeed = aSeed;
        vec3 p = position;
        p.x += sin(uTime * 0.9 + aSeed * 12.0) * 0.6;
        p.y += cos(uTime * 0.7 + aSeed * 9.0) * 0.25;
        p.z += sin(uTime * 0.8 + aSeed * 7.0) * 0.6;
        vec4 mvPosition = modelViewMatrix * vec4(p, 1.0);
        gl_PointSize = clamp(44.0 / max(1.0, -mvPosition.z * 0.08), 6.0, 28.0);
        gl_Position = projectionMatrix * mvPosition;
      }
    `,
    fragmentShader: `
      varying float vSeed;
      uniform float uDensity;
      void main() {
        float d = length(gl_PointCoord - vec2(0.5));
        if (d > 0.5) discard;
        float soft = smoothstep(0.5, 0.0, d);
        vec3 toxic = mix(vec3(0.55, 0.82, 0.24), vec3(0.85, 0.72, 0.15), fract(vSeed * 3.17));
        gl_FragColor = vec4(toxic, soft * (0.18 + 0.42 * uDensity));
      }
    `
  });
}
