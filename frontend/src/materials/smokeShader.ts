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
        float t = mod(uTime * 0.35 + aSeed * 7.0, 1.0);
        vLife = t;
        vec3 p = position;
        p.y += t * 3.0;
        p.x += sin(uTime * 0.8 + aSeed * 15.0) * (0.4 + t * 1.3);
        p.z += cos(uTime * 0.7 + aSeed * 11.0) * (0.4 + t * 1.3);
        vec4 mvPosition = modelViewMatrix * vec4(p, 1.0);
        gl_PointSize = clamp((55.0 * (0.5 + t)) / max(1.0, -mvPosition.z * 0.07), 8.0, 42.0);
        gl_Position = projectionMatrix * mvPosition;
      }
    `,
    fragmentShader: `
      varying float vLife;
      uniform float uOpacity;
      void main() {
        float d = length(gl_PointCoord - vec2(0.5));
        if (d > 0.5) discard;
        float soft = smoothstep(0.5, 0.05, d);
        float fade = sin(vLife * 3.14159);
        vec3 smokeCol = mix(vec3(0.45, 0.49, 0.54), vec3(0.18, 0.21, 0.25), vLife);
        gl_FragColor = vec4(smokeCol, soft * fade * uOpacity * 0.55);
      }
    `
  });
}
