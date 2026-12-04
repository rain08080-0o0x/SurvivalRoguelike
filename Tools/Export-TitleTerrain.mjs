import { readFile, writeFile, mkdir } from 'node:fs/promises';
import { resolve, join } from 'node:path';
import { pathToFileURL } from 'node:url';
import { createHash } from 'node:crypto';

const [source, output] = process.argv.slice(2);
if (!source || !output || process.argv.length !== 4)
  throw new Error('Usage: node Tools/Export-TitleTerrain.mjs source/abyss-terrain.js output-directory');
const sourcePath = resolve(source);
const { createAbyssTerrain } = await import(pathToFileURL(sourcePath).href);
const surfaces = createAbyssTerrain({ anchors: [], add() {} }, []);
const scale = 0.04;
const vertices = [];
const indices = [];
const unique = new Map();
const bounds = { min: [Infinity, Infinity, Infinity], max: [-Infinity, -Infinity, -Infinity] };
for (const { color, positions } of surfaces) {
  if (positions.length % 9 !== 0) throw new Error('Invalid triangle data');
  for (let i = 0; i < positions.length; i += 9) {
    const p = [0, 3, 6].map(offset => Array.from(positions.subarray(i + offset, i + offset + 3), v => v * scale));
    if (!p.flat().every(Number.isFinite)) throw new Error('Non-finite position');
    const u = p[1].map((v, a) => v - p[0][a]);
    const v = p[2].map((v, a) => v - p[0][a]);
    const n = [u[1]*v[2]-u[2]*v[1], u[2]*v[0]-u[0]*v[2], u[0]*v[1]-u[1]*v[0]];
    const length = Math.hypot(...n);
    if (length < 1e-9) continue;
    const normal = n.map(v => v / length);
    const rgb = [16, 8, 0].map(shift => ((color >>> shift) & 255) / 255);
    for (const point of p) {
      const vertex = [...point, ...normal, ...rgb, 1].map(Math.fround);
      const key = vertex.join(',');
      let index = unique.get(key);
      if (index === undefined) {
        index = vertices.length / 10;
        unique.set(key, index);
        vertices.push(...vertex);
        point.forEach((v, axis) => {
          bounds.min[axis] = Math.min(bounds.min[axis], v);
          bounds.max[axis] = Math.max(bounds.max[axis], v);
        });
      }
      indices.push(index);
    }
  }
}
if (!indices.length) throw new Error('Empty title terrain');
// NTTL v1: magic, version, vertex count, index count; float3 position/normal, float4 color; uint32 indices.
const data = Buffer.alloc(16 + vertices.length * 4 + indices.length * 4);
data.write('NTTL');
data.writeUInt32LE(1, 4);
data.writeUInt32LE(vertices.length / 10, 8);
data.writeUInt32LE(indices.length, 12);
vertices.forEach((v, i) => data.writeFloatLE(v, 16 + i * 4));
indices.forEach((v, i) => data.writeUInt32LE(v, 16 + vertices.length * 4 + i * 4));
await mkdir(resolve(output), { recursive: true });
await writeFile(join(output, 'terrain.nmesh'), data);
const manifest = { format: 'NTTL', version: 1, sourceSha256: createHash('sha256').update(await readFile(sourcePath)).digest('hex'),
  scale, vertices: vertices.length / 10, triangles: indices.length / 3, bounds,
  meshSha256: createHash('sha256').update(data).digest('hex') };
await writeFile(join(output, 'terrain.json'), JSON.stringify(manifest, null, 2) + '\n');
console.log(JSON.stringify(manifest));
