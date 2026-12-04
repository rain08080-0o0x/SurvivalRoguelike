import { createHash } from 'node:crypto';
import { readFile, mkdir, writeFile } from 'node:fs/promises';
import { resolve, join } from 'node:path';
import { pathToFileURL } from 'node:url';
import { validateProject } from './WebTerrainEditor/terrain-edits.mjs';
import { exportTerrain } from './WebTerrainEditor/export-terrain.mjs';

const args = process.argv.slice(2);
const options = {};
for (let index = 0; index < args.length; index += 2) {
  const key = args[index];
  if (!['--source', '--output', '--scale', '--region', '--edits'].includes(key) || !args[index + 1]) {
    throw new Error('Usage: node Tools/Export-WebTerrain.mjs --source abyss-terrain.js --output directory [--scale 0.075]');
  }
  options[key.slice(2)] = args[index + 1];
}
if (!options.source || !options.output) throw new Error('--source and --output are required');
const scale = Number(options.scale ?? 0.075);
if (!Number.isFinite(scale) || scale <= 0) throw new Error('scale must be positive and finite');
const region = options.region ?? 'seeker-camp';

const sourcePath = resolve(options.source);
const sourceText = await readFile(sourcePath);
const { createAbyssTerrain } = await import(pathToFileURL(sourcePath).href);
const project = options.edits ? validateProject(JSON.parse(await readFile(options.edits,'utf8'))) : null;
const output = resolve(options.output);
await mkdir(output,{recursive:true});
const files = [];
const manifest = exportTerrain({createAbyssTerrain,project,region,scale,includeCollisionJson:!project,
  sourceSha256:createHash('sha256').update(sourceText).digest('hex'),
  write:(name,data)=>files.push([name,data])});
for(const [name,data] of files) await writeFile(join(output,name),data);
console.log(JSON.stringify(manifest,null,2));
