import { createAbyssTerrain } from './abyss-terrain.mjs';
import { captureTerrain, layers, validateProject } from './terrain-edits.mjs';
import { makePreview } from './preview.mjs';
import { exportTerrain } from './export-terrain.mjs';
import { makeZip } from './zip.mjs';

let base;
self.onmessage=async ({data:{id,action,project,layer}})=>{
  try {
    validateProject(project);
    base ??= captureTerrain(createAbyssTerrain);
    if(action==='preview'){
      const result=makePreview(base,project,layer);
      self.postMessage({id,result},[result.data.buffer]);
      return;
    }
    if(action!=='export')throw Error('Unknown editor action');
    const source=await fetch(new URL('./abyss-terrain.mjs',import.meta.url));
    if(!source.ok)throw Error('地形ソースを読み込めません。');
    const hash=await crypto.subtle.digest('SHA-256',await source.arrayBuffer());
    const sourceSha256=Array.from(new Uint8Array(hash),v=>v.toString(16).padStart(2,'0')).join('');
    const files=[['project.json',JSON.stringify(project,null,2)]];
    for(const [region,folder] of new Map(layers.map(l=>[l.region,l.folder]))) {
      exportTerrain({base,project,region,sourceSha256,write:(file,data)=>
        files.push([`Assets/Models/WebTerrain/${folder}/${file}`,data])});
    }
    self.postMessage({id,result:makeZip(files)});
  } catch(error) { self.postMessage({id,error:error.message}); }
};
