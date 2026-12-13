import * as THREE from 'three';
import type { Point2D, Point3D } from '../types/snapshot';

/** Build a 2D polygonal ShapeGeometry in XZ plane with upward (+Y) front-face normals. */
export function buildPolygonShapeGeometry(boundary: readonly Point2D[]): THREE.ShapeGeometry {
  const shape = new THREE.Shape();
  if (boundary.length === 0) {
    shape.moveTo(0, 0);
    shape.lineTo(1, 0);
    shape.lineTo(1, -1);
    shape.lineTo(0, -1);
  } else {
    const first = boundary[0]!;
    shape.moveTo(first.x, -first.y);
    for (let i = 1; i < boundary.length; i += 1) {
      const pt = boundary[i]!;
      shape.lineTo(pt.x, -pt.y);
    }
    shape.closePath();
  }
  const geo = new THREE.ShapeGeometry(shape);
  geo.rotateX(-Math.PI / 2);
  return geo;
}

/** Build thin extruded perimeter walls around a room polygon in XZ (+X, +Z) rising +Y. */
export function buildExtrudedRoomPerimeterGeometry(
  boundary: readonly Point2D[],
  heightM: number,
  wallThickness = 0.18
): THREE.ExtrudeGeometry {
  const shape = new THREE.Shape();
  const minX = boundary.reduce((m, p) => Math.min(m, p.x), Infinity);
  const maxX = boundary.reduce((m, p) => Math.max(m, p.x), -Infinity);
  const minY = boundary.reduce((m, p) => Math.min(m, p.y), Infinity);
  const maxY = boundary.reduce((m, p) => Math.max(m, p.y), -Infinity);

  if (
    !Number.isFinite(minX) ||
    maxX - minX <= wallThickness * 2 ||
    maxY - minY <= wallThickness * 2
  ) {
    shape.moveTo(0, 0);
    shape.lineTo(2, 0);
    shape.lineTo(2, -2);
    shape.lineTo(0, -2);
    shape.closePath();
  } else {
    shape.moveTo(minX, -maxY);
    shape.lineTo(maxX, -maxY);
    shape.lineTo(maxX, -minY);
    shape.lineTo(minX, -minY);
    shape.closePath();

    const hole = new THREE.Path();
    hole.moveTo(minX + wallThickness, -(maxY - wallThickness));
    hole.lineTo(maxX - wallThickness, -(maxY - wallThickness));
    hole.lineTo(maxX - wallThickness, -(minY + wallThickness));
    hole.lineTo(minX + wallThickness, -(minY + wallThickness));
    hole.closePath();
    shape.holes.push(hole);
  }

  const geo = new THREE.ExtrudeGeometry(shape, {
    depth: heightM,
    bevelEnabled: false,
    steps: 1
  });
  geo.rotateX(-Math.PI / 2);
  return geo;
}

/** Build a smooth TubeGeometry for a SafeRoute waypoint list. */
export function buildRouteTubeGeometry(
  waypoints: readonly Point3D[],
  radius = 0.16
): THREE.TubeGeometry {
  const pts =
    waypoints.length >= 2
      ? waypoints.map((p) => new THREE.Vector3(p.x, p.y, p.z))
      : [new THREE.Vector3(0, 0, 0), new THREE.Vector3(1, 0, 0)];
  const curve = new THREE.CatmullRomCurve3(pts, false, 'catmullrom', 0.12);
  return new THREE.TubeGeometry(curve, Math.max(8, pts.length * 10), radius, 8, false);
}

/** Create deterministic seeded point buffer for procedural particle effects. */
export function buildSeededParticleBuffer(
  count: number,
  spreadRadius: number,
  verticalSpread = 1.0,
  seedOffset = 1
): THREE.BufferGeometry {
  const positions = new Float32Array(count * 3);
  const seeds = new Float32Array(count);
  let state = (seedOffset * 1664525 + 1013904223) >>> 0;
  const rand = () => {
    state = (Math.imul(1664525, state) + 1013904223) >>> 0;
    return state / 4294967296;
  };

  for (let i = 0; i < count; i += 1) {
    const angle = rand() * Math.PI * 2;
    const rad = Math.sqrt(rand()) * spreadRadius;
    positions[i * 3] = Math.cos(angle) * rad;
    positions[i * 3 + 1] = rand() * verticalSpread;
    positions[i * 3 + 2] = Math.sin(angle) * rad;
    seeds[i] = rand();
  }

  const geo = new THREE.BufferGeometry();
  geo.setAttribute('position', new THREE.BufferAttribute(positions, 3));
  geo.setAttribute('aSeed', new THREE.BufferAttribute(seeds, 1));
  return geo;
}
