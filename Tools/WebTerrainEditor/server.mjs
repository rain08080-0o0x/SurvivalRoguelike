import { createServer } from 'node:http';
import { readFile, mkdir, writeFile, mkdtemp } from 'node:fs/promises';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { spawn } from 'node:child_process';
import { captureTerrain, layers, validateProject, visitEditedTerrain } from './terrain-edits.mjs';

const here = dirname(fileURLToPath(import.meta.url));
const root = resolve(here, '../..');
if (process.argv.length !== 3) throw new Error('Usage: node Tools/WebTerrainEditor/server.mjs path/to/abyss-terrain.js');
const source = resolve(process.argv[2]);
const { createAbyssTerrain } = await import(pathToFileURL(source).href);
const base = captureTerrain(createAbyssTerrain);
const address = '127.0.0.1:4175';
const types = new Map([['/', ['index.html','text/html']], ['/editor.mjs',['editor.mjs','text/javascript']],
  ['/style.css',['style.css','text/css']], ['/terrain-edits.mjs',['terrain-edits.mjs','text/javascript']]]);
for (const file of ['worker.mjs','preview.mjs','export-terrain.mjs','zip.mjs','abyss-terrain.mjs','object-catalog.mjs'])
  types.set('/'+file,[file,'text/javascript']);
const buildings = [...base.buildings].map(([id, position]) => ({ id, position }));

async function readRequest(request) {
  if (!request.headers['content-type']?.startsWith('application/json')) throw Error('JSON is required.');
  const pieces = [];
  let size = 0;
  for await (const chunk of request) {
    size += chunk.length;
    if (size > 1024 * 1024) throw Error('Project exceeds 1 MiB.');
    pieces.push(chunk);
  }
  return JSON.parse(Buffer.concat(pieces));
}

function preview(project, layer) {
  const {low, high} = layer;
  const instances = [...buildings, ...project.buildings.filter(b => b.op === 'copy').map(b =>
    ({id:b.instance,source:b.id,position:b.position,angle:b.angle}))];
  const buildingIndex = new Map(instances.map(({id}, i) => [id,i+1]));
  const data = new Float32Array((base.triangles.length + project.roads.length * 200) * 18);
  const overflow = [];
  let count = 0;
  const anchors = visitEditedTerrain(base, project, (color, points, kind, id) => {
    if (points.every(p => p[1] < low) || points.every(p => p[1] > high)) return;
    const record = points.flatMap(p => [p[0],p[1],p[2],color,buildingIndex.get(id) ?? 0,kind ? 1 : 0]);
    if (count + 18 <= data.length) data.set(record,count); else overflow.push(...record);
    count += 18;
  });
  const metadata = Buffer.from(JSON.stringify({ anchors, buildings:instances }));
  const length = Buffer.alloc(4);
  length.writeUInt32LE(metadata.length);
  return Buffer.concat([length,metadata,Buffer.from(data.buffer,0,Math.min(count,data.length)*4),
    Buffer.from(Float32Array.from(overflow).buffer)]);
}

async function exportGame(project) {
  const temp = join(root,'Temp','WebTerrainEditor');
  await mkdir(temp,{recursive:true});
  const job = await mkdtemp(join(temp,'export-'));
  const edits = join(job,'project.json');
  await writeFile(edits,JSON.stringify(project,null,2));
  const folders = new Set();
  for (const {region,folder} of layers) {
    if (folders.has(folder)) continue;
    folders.add(folder);
    const destination = join(job,'Assets','Models','WebTerrain',folder);
    await new Promise((ok,fail) => {
      const child = spawn(process.execPath,[join(root,'Tools','Export-WebTerrain.mjs'),
        '--source',source,'--region',region,'--edits',edits,'--output',destination],{stdio:['ignore','ignore','pipe']});
      let error = '';
      child.stderr.on('data', chunk => error += chunk);
      child.on('error',fail);
      child.on('exit', code => code === 0 ? ok() : fail(Error(error || `Export failed: ${region}`)));
    });
  }
  return { directory: job };
}

createServer(async (request,response) => {
  if (request.headers.host !== address || (request.headers.origin && request.headers.origin !== `http://${address}`)) {
    response.writeHead(403).end();
    return;
  }
  try {
    const url = new URL(request.url,`http://${address}`);
    if (request.method === 'GET' && types.has(url.pathname)) {
      const [file,type] = types.get(url.pathname);
      response.writeHead(200, {'Content-Type': `${type}; charset=utf-8`}).end(await readFile(join(here,file)));
    } else if (request.method === 'POST' && url.pathname === '/preview') {
      const layer = layers[Number(url.searchParams.get('layer'))];
      if (!layer) throw Error('不明な階層です。');
      const data = preview(validateProject(await readRequest(request)),layer);
      response.writeHead(200,{'Content-Type':'application/octet-stream'}).end(data);
    } else if (request.method === 'POST' && url.pathname === '/export') {
      const result = await exportGame(validateProject(await readRequest(request)));
      response.writeHead(200,{'Content-Type':'application/json'}).end(JSON.stringify(result));
    } else response.writeHead(404).end();
  } catch (error) {
    response.writeHead(400,{'Content-Type':'text/plain; charset=utf-8'}).end(error.message);
  }
}).listen(4175,'127.0.0.1',() => console.log(`Naraku Terrain Editor: http://${address}`));
