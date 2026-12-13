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
        float t = mod(uTime * 1.4 + aSeed * 6.2831, 1.0);
        vHeight = t;
        p.y += t * (2.2 + uIntensity * 1.6);
        p.x += sin(uTime * 3.5 + aSeed * 12.0) * 0.35 * t;
        p.z += cos(uTime * 3.1 + aSeed * 10.0) * 0.35 * t;
        vec4 mvPosition = modelViewMatrix * vec4(p, 1.0);
        gl_PointSize = clamp((38.0 * (1.1 - t * 0.7)) / max(1.0, -mvPosition.z * 0.08), 4.0, 26.0);
        gl_Position = projectionMatrix * mvPosition;
      }
    `,
    fragmentShader: `
      varying float vHeight;
      uniform float uIntensity;
      void main() {
        vec2 c = gl_PointCoord - vec2(0.5);
        float d = length(c);
        if (d > 0.5) discard;
        float radial = 1.0 - smoothstep(0.0, 0.5, d);
        vec3 hot = mix(vec3(1.0, 0.92, 0.45), vec3(1.0, 0.36, 0.05), vHeight);
        vec3 col = mix(hot, vec3(0.85, 0.12, 0.05), smoothstep(0.4, 1.0, vHeight));
        float alpha = radial * (1.0 - vHeight) * (0.55 + 0.45 * uIntensity);
        gl_FragColor = vec4(col * 1.3, alpha);
      }
    `
  });
}
