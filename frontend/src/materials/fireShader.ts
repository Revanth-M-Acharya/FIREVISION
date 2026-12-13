import * as THREE from 'three';

export function createFireShaderMaterial(intensity = 0.8): THREE.ShaderMaterial {
  return new THREE.ShaderMaterial({
    transparent: true,
    depthWrite: false,
    blending: THREE.AdditiveBlending,
    uniforms: {
      uTime: { value: 0 },
      uIntensity: { value: intensity }
    },
    vertexShader: `
      attribute float aSeed;
      varying float vSeed;
      varying float vHeight;
      uniform float uTime;
      uniform float uIntensity;
      void main() {
        vSeed = aSeed;
        vec3 p = position;
        float speed = 1.25 + 0.45 * fract(aSeed * 3.17);
        float t = mod(uTime * speed + aSeed * 6.2831, 1.0);
        vHeight = t;
        p.y += t * (2.4 + uIntensity * 1.8);
        float swirl = t * (0.28 + 0.25 * uIntensity);
        p.x += sin(uTime * 4.2 + aSeed * 14.0) * swirl;
        p.z += cos(uTime * 3.7 + aSeed * 11.0) * swirl;
        vec4 mvPosition = modelViewMatrix * vec4(p, 1.0);
        gl_PointSize = clamp((42.0 * (1.15 - t * 0.72)) / max(1.0, -mvPosition.z * 0.08), 4.0, 28.0);
        gl_Position = projectionMatrix * mvPosition;
      }
    `,
    fragmentShader: `
      varying float vSeed;
      varying float vHeight;
      uniform float uIntensity;
      void main() {
        vec2 c = gl_PointCoord - vec2(0.5);
        float d = length(c);
        if (d > 0.5) discard;
        float radial = pow(1.0 - smoothstep(0.0, 0.5, d), 1.4);
        vec3 core = mix(vec3(1.0, 0.96, 0.65), vec3(1.0, 0.48, 0.08), smoothstep(0.0, 0.45, vHeight));
        vec3 col = mix(core, vec3(0.75, 0.09, 0.04), smoothstep(0.42, 1.0, vHeight));
        float flicker = 0.85 + 0.15 * sin(vSeed * 40.0 + vHeight * 8.0);
        float alpha = radial * (1.0 - vHeight) * (0.52 + 0.45 * uIntensity) * flicker;
        gl_FragColor = vec4(col * 1.25, alpha);
      }
    `
  });
}
