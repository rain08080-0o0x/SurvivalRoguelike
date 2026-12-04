import { readFile, stat, writeFile, rename } from 'node:fs/promises';
import { join } from 'node:path';
import { packStreamMesh } from './WebTerrainEditor/stream-mesh.mjs';

const root = process.argv[2];
if (!root) throw Error('Usage: node Tools/Pack-WebTerrain.mjs <Assets/Models/WebTerrain>');
const builderTime = Math.max((await stat(new URL(import.meta.url))).mtimeMs,
  (await stat(new URL('./WebTerrainEditor/stream-mesh.mjs', import.meta.url))).mtimeMs);
for (const [folder, basename] of [['UpperLayers', 'upper-layers'], ['Layer3', 'layer-3'],
  ['Layer4', 'layer-4'], ['Layer5', 'layer-5']]) {
  const base = join(root, folder, basename);
  const output = base + '.chunks';
  const inputs = [base + '.gltf', base + '.bin'];
  const inputTime = Math.max(builderTime, ...(await Promise.all(inputs.map(path => stat(path)))).map(s => s.mtimeMs));
  const compiled = await stat(output).catch(error => {
    if (error.code !== 'ENOENT') throw error;
    return null;
  });
  if (compiled && compiled.mtimeMs >= inputTime && !process.argv.includes('--force')) continue;
  const [json, binary] = await Promise.all([readFile(inputs[0], 'utf8'), readFile(inputs[1])]);
  const temporary = output + '.tmp';
  await writeFile(temporary, packStreamMesh(JSON.parse(json), binary));
  await rename(temporary, output);
}
