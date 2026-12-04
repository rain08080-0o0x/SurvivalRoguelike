import { captureTerrain, layers, visitEditedTerrain } from './terrain-edits.mjs';
import { objectAssets } from './object-catalog.mjs';
import { packStreamMesh } from './stream-mesh.mjs';

function concat(parts) {
  const result = new Uint8Array(parts.reduce((n,p)=>n+p.length,0));
  let offset=0;
  for(const part of parts){result.set(part,offset);offset+=part.length;}
  return result;
}

function base64(bytes){
  if(typeof Buffer!=='undefined') return Buffer.from(bytes.buffer,bytes.byteOffset,bytes.byteLength).toString('base64');
  const parts=[];
  for(let i=0;i<bytes.length;i+=0x6000) parts.push(btoa(String.fromCharCode(...bytes.subarray(i,i+0x6000))));
  return parts.join('');
}

export function exportTerrain({createAbyssTerrain,base,project,region,scale=0.075,sourceSha256,includeCollisionJson=false,write}) {
const origin = [-637.38, -497.02, -110.6];
let bounds = { min: [-850, -800, -300], max: [-200, -250, 150] };
if (!Number.isFinite(scale) || scale <= 0) throw new Error('scale must be positive and finite');
const deepRegions = new Map([
  ['layer-3', { label: 'deep', minY: -3350, maxY: -850 }],
  ['layer-4', { label: 'basins', minY: -5540, maxY: -3200 }],
  ['layer-5', { label: 'lake', minY: -6200, maxY: -5350 }],
]);
const deepRegion = deepRegions.get(region);
if (!['seeker-camp', 'upper-layers'].includes(region) && !deepRegion) throw new Error('Unknown region');
if (region === 'upper-layers') bounds = { min: [-4000, -850, -4000], max: [4000, 500, 4000] };
if (deepRegion) bounds = { min: [-4000, deepRegion.minY, -4000], max: [4000, deepRegion.maxY, 4000] };
const basename = region;

function clipTriangle(points) {
  let polygon = points;
  for (let axis = 0; axis < 3; axis++) {
    for (const side of ['min', 'max']) {
      const edge = bounds[side][axis];
      const inside = point => side === 'min' ? point[axis] >= edge : point[axis] <= edge;
      const clipped = [];
      for (let index = 0; index < polygon.length; index++) {
        const a = polygon[index];
        const b = polygon[(index + 1) % polygon.length];
        const aInside = inside(a);
        const bInside = inside(b);
        if (aInside) clipped.push(a);
        if (aInside !== bInside) {
          const t = (edge - a[axis]) / (b[axis] - a[axis]);
          const intersection = a.map((value, coordinate) => value + t * (b[coordinate] - value));
          intersection[axis] = edge;
          clipped.push(intersection);
        }
      }
      polygon = clipped;
      if (polygon.length < 3) return [];
    }
  }
  const triangles = [];
  for (let index = 1; index + 1 < polygon.length; index++)
    triangles.push([polygon[0], polygon[index], polygon[index + 1]]);
  return triangles;
}

const transform = point => point.map((value, axis) => (value - origin[axis]) * scale);
function normalOf([a, b, c]) {
  const u = b.map((value, axis) => value - a[axis]);
  const v = c.map((value, axis) => value - a[axis]);
  const normal = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]];
  const length = Math.hypot(...normal);
  return length > 1e-10 ? normal.map(value => value / length) : null;
}

const collisionFaces = [];
const walk = {
  anchors: [],
  add(kind, ...points) {
    for (const triangle of clipTriangle(points)) {
      const transformed = triangle.map(transform);
      if (normalOf(transformed)) collisionFaces.push({ kind, points: transformed });
    }
  },
};
let surfaces;
if (project) {
  base ??= captureTerrain(createAbyssTerrain);
  const colors = new Map();
  walk.anchors = visitEditedTerrain(base, project, (color, points, kind) => {
    if (!colors.has(color)) colors.set(color, []);
    colors.get(color).push(...points[0], ...points[1], ...points[2]);
    if (kind) walk.add(kind, ...points);
  }, (kind, points) => walk.add(kind, ...points));
  surfaces = [...colors].map(([color, positions]) => ({ color, positions: Float32Array.from(positions) }));
} else {
  surfaces = createAbyssTerrain(walk, []);
}
const checkpoints = deepRegion ? walk.anchors.filter(anchor => anchor.layer === deepRegion.label) : [];
if (deepRegion && checkpoints.length < 2) throw new Error('Layer checkpoints are missing');
const gltf = {
  asset: { version: '2.0', generator: 'Naraku Web terrain extraction' },
  scene: 0, scenes: [{ nodes: [0] }], nodes: [{ mesh: 0 }],
  meshes: [{ primitives: [] }], materials: [], accessors: [], bufferViews: [], buffers: [],
};
const buffers = [];
let byteLength = 0;
function appendAttribute(values) {
  const floats = Float32Array.from(values);
  const buffer = new Uint8Array(floats.buffer);
  const view = gltf.bufferViews.length;
  gltf.bufferViews.push({ buffer: 0, byteOffset: byteLength, byteLength: buffer.length, target: 34962 });
  buffers.push(buffer);
  byteLength += buffer.length;
  const min = [Infinity, Infinity, Infinity];
  const max = [-Infinity, -Infinity, -Infinity];
  for (let index = 0; index < values.length; index++) {
    const axis = index % 3;
    min[axis] = Math.min(min[axis], floats[index]);
    max[axis] = Math.max(max[axis], floats[index]);
  }
  const accessor = gltf.accessors.length;
  gltf.accessors.push({ bufferView: view, componentType: 5126, count: values.length / 3, type: 'VEC3', min, max });
  return accessor;
}

let renderTriangles = 0;
for (const surface of surfaces) {
  const positions = [];
  const normals = [];
  for (let offset = 0; offset < surface.positions.length; offset += 9) {
    const sourceTriangle = [0, 3, 6].map(index => Array.from(surface.positions.subarray(offset + index, offset + index + 3)));
    for (const triangle of clipTriangle(sourceTriangle)) {
      // glTFではZを反転して面の向きも反転し、既存ローダーで元の向きへ戻す。
      const transformed = [triangle[0], triangle[2], triangle[1]].map(point => {
        const result = transform(point);
        result[2] *= -1;
        return result;
      });
      const normal = normalOf(transformed);
      if (!normal) continue;
      for (const point of transformed) {
        positions.push(...point);
        normals.push(...normal);
      }
      renderTriangles++;
    }
  }
  if (!positions.length) continue;
  const color = [16, 8, 0].map(shift => ((surface.color >> shift) & 255) / 255);
  const material = gltf.materials.length;
  gltf.materials.push({
    name: 'color_' + surface.color.toString(16).padStart(6, '0'),
    doubleSided: true,
    pbrMetallicRoughness: { baseColorFactor: [...color, 1], metallicFactor: 0, roughnessFactor: 1 },
  });
  gltf.meshes[0].primitives.push({
    attributes: { POSITION: appendAttribute(positions), NORMAL: appendAttribute(normals) },
    material, mode: 4,
  });
}
if (!renderTriangles || !collisionFaces.length) throw new Error('The selected region contains no usable terrain');
gltf.buffers.push({ uri: basename + '.bin', byteLength });
const counts = {};
for (const face of collisionFaces) counts[face.kind] = (counts[face.kind] ?? 0) + 1;
const manifest = {
  stage: 'source-extraction', region,
  sourceSha256: sourceSha256,
  sourceBounds: bounds, sourceOrigin: origin, scale,
  gameAxes: ['+X', '+Y', '+Z'], modelImportFlip: 'ZFlip',
  renderTriangles, collisionTriangles: collisionFaces.length,
  colorGroups: gltf.materials.length, collisionKinds: counts,
  start: transform(deepRegion ? checkpoints[0].feet :
    region === 'upper-layers' ? walk.anchors[0].feet : [-337.05, -497.01, -57.44]),
  campEntrance: transform(origin),
  anchors: walk.anchors.filter(anchor => anchor.feet.every((value, axis) =>
    value >= bounds.min[axis] && value <= bounds.max[axis])).map(anchor => ({ ...anchor, feet: transform(anchor.feet) })),
};
write(basename + '.gltf', JSON.stringify(gltf, null, 2) + '\n');
const renderBuffer = concat(buffers);
write(basename + '.bin', renderBuffer);
if (project) write(basename + '.chunks', packStreamMesh(gltf, renderBuffer));
if (includeCollisionJson && !deepRegion) write('collision-triangles.json', JSON.stringify({ faces: collisionFaces }) + '\n');
const collisionModel = {
  asset: { version: '2.0', generator: 'Naraku Web terrain collision' },
  scene: 0, scenes: [{ nodes: [] }], nodes: [], meshes: [], materials: [],
  bufferViews: [], accessors: [], buffers: [],
};
const collisionBuffers = [];
let collisionBytes = 0;
for (const kind of Object.keys(counts)) {
  const values = collisionFaces.filter(face => face.kind === kind).flatMap(face => face.points.flat());
  const floats = Float32Array.from(values);
  const buffer = new Uint8Array(floats.buffer);
  const index = collisionModel.meshes.length;
  const min = [Infinity, Infinity, Infinity], max = [-Infinity, -Infinity, -Infinity];
  values.forEach((value, offset) => {
    const axis = offset % 3;
    min[axis] = Math.min(min[axis], value);
    max[axis] = Math.max(max[axis], value);
  });
  collisionModel.bufferViews.push({ buffer: 0, byteOffset: collisionBytes, byteLength: buffer.length });
  collisionModel.accessors.push({ bufferView: index, componentType: 5126, count: values.length / 3, type: 'VEC3', min, max });
  collisionModel.materials.push({ name: kind });
  collisionModel.meshes.push({ name: kind, primitives: [{ attributes: { POSITION: index }, material: index, mode: 4 }] });
  collisionModel.nodes.push({ name: kind, mesh: index });
  collisionModel.scenes[0].nodes.push(index);
  collisionBuffers.push(buffer);
  collisionBytes += buffer.length;
}
collisionModel.buffers.push({ byteLength: collisionBytes,
  uri: 'data:application/octet-stream;base64,' + base64(concat(collisionBuffers)) });
write(basename + '-collision.gltf', JSON.stringify(collisionModel) + '\n');
if (deepRegion) {
  write('checkpoints.txt',
    checkpoints.map(({ feet }) => transform(feet).join(' ')).join('\n') + '\n');
}
if (region === 'upper-layers') {
  const trail = surfaces.find(surface => surface.color === 0xa09470);
  if (!trail) throw new Error('First-layer trail mesh was not found');
  const slices = new Map();
  for (let index = 0; index < trail.positions.length; index += 3) {
    const x = trail.positions[index], z = trail.positions[index + 2];
    const bearing = (Math.atan2(z / 0.89, x) + 2 * Math.PI) % (2 * Math.PI);
    const key = Math.round(bearing * 80 / Math.PI);
    const sum = slices.get(key) ?? [0,0,0];
    sum[0] += x; sum[1] += z; sum[2]++;
    slices.set(key, sum);
  }
  const route = [transform(walk.anchors[0].feet),
    ...[...slices].sort(([a],[b]) => a-b).map(([,sum]) => transform([sum[0]/sum[2], origin[1], sum[1]/sum[2]])),
    transform(walk.anchors.find(anchor => anchor.layer === 'forest').feet)];
  write('upper-layers-route.txt',
    route.map(point => point.join(' ')).join('\n') + '\n');
}
if(project){
  const objects=(project.objects??[]).filter(object=>layers[object.layer].region===region);
  const records=objects.map(object=>{
    const asset=objectAssets.get(object.asset);
    return [asset.kind,asset.id,...transform(object.position),object.turn].join(' ');
  });
  write('objects.txt', ['NARAKU_WEB_OBJECTS 1',...records].join('\n')+'\n');
}
write('manifest.json', JSON.stringify(manifest, null, 2) + '\n');
return manifest;
}
