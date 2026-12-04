import { mkdir, copyFile, writeFile } from 'node:fs/promises';
import { join, resolve } from 'node:path';

if(process.argv.length!==3)throw Error('Usage: node Tools/WebTerrainEditor/build-pages.mjs output-directory');
const output=resolve(process.argv[2]);
await mkdir(output,{recursive:true});
for(const file of ['index.html','style.css','editor.mjs','terrain-edits.mjs','preview.mjs',
  'worker.mjs','export-terrain.mjs','stream-mesh.mjs','zip.mjs','abyss-terrain.mjs','object-catalog.mjs'])
  await copyFile(new URL(file,import.meta.url),join(output,file));
await writeFile(join(output,'.nojekyll'),'');
