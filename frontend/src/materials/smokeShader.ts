import * as THREE from 'three';

export function createSmokeShaderMaterial(opacity = 0.6): THREE.ShaderMaterial {
  return new THREE.ShaderMaterial({
    transparent: true,
    depthWrite: false,
    uniforms: {
      uTime: { value: 0 },
      uOpacity: { value: opacity }
    },
    vertexShader: `
      attribute float aSeed;
      varying float vLife;
      uniform float uTime;
      void main() {
        float t = mod(uTime * 0.32 + aSeed * 7.0, 1.0);
        vLife = t;
        vec3 p = position;
        p.y += t * 3.4;
        p.x += sin(uTime * 0.85 + aSeed * 15.0) * (0.38 + t * 1.45);
        p.z += cos(uTime * 0.72 + aSeed * 11.0) * (0.38 + t * 1.45);
        vec4 mvPosition = modelViewMatrix * vec4(p, 1.0);
        gl_PointSize = clamp((60.0 * (0.45 + t * 1.1)) / max(1.0, -mvPosition.z * 0.07), 8.0, 48.0);
        gl_Position = projectionMatrix * mvPosition;
      }
    `,
    fragmentShader: `
      varying float vLife;
      uniform float uOpacity;
      void main() {
        float d = length(gl_PointCoord - vec2(0.5));
        if (d > 0.5) discard;
        float soft = pow(smoothstep(0.5, 0.04, d), 1.3);
        float fade = sin(vLife * 3.14159);
        // Subtle warm fire-bounce illumination at plume base fading to dark soot aloft
        vec3 baseGlow = vec3(0.46, 0.31, 0.25);
        vec3 sootAloft = vec3(0.15, 0.17, 0.20);
        vec3 smokeCol = mix(baseGlow, sootAloft, smoothstep(0.0, 0.65, vLife));
        gl_FragColor = vec4(smokeCol, soft * fade * uOpacity * 0.52);
      }
    `
  });
}
