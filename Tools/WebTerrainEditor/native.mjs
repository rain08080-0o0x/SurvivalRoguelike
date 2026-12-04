import { readFile, writeFile, mkdir } from 'node:fs/promises';
import { createHash } from 'node:crypto';
import { join, resolve } from 'node:path';
import { createAbyssTerrain } from './abyss-terrain.mjs';
import { emptyProject, captureTerrain, validateProject, layers } from './terrain-edits.mjs';
import { makePreview } from './preview.mjs';
import { exportTerrain } from './export-terrain.mjs';
import { objectCatalog } from './object-catalog.mjs';

async function main() {
  const [action, workspace, input, parameter] = process.argv.slice(2);
  const project=input==='-'?emptyProject():validateProject(JSON.parse(await readFile(input,'utf8')));
  const base=captureTerrain(createAbyssTerrain);
  if(action==='export') {
    const output=resolve(parameter);
    const sourceSha256=createHash('sha256').update(await readFile(new URL('./abyss-terrain.mjs',import.meta.url))).digest('hex');
    for(const [region,folder] of new Map(layers.map(l=>[l.region,l.folder]))) {
      const path=join(output,'Assets','Models','WebTerrain',folder);
      await mkdir(path,{recursive:true});
      const files=[];
      exportTerrain({base,project,region,sourceSha256,write:(file,data)=>files.push([file,data])});
      for(const [file,data] of files)await writeFile(join(path,file),data);
    }
    await writeFile(join(output,'project.json'),JSON.stringify(project,null,2));
    return;
  }
  if(action!=='preview')throw Error('Unknown action');
  const operationPath=process.argv[6];
  if(operationPath) {
    const {key,edit}=JSON.parse(await readFile(operationPath,'utf8'));
    if(!Object.hasOwn(emptyProject(),key)||key==='version')throw Error('Unknown edit type');
    if(key==='checkpoints')project.checkpoints=project.checkpoints.filter(c=>c.index!==edit.index);
    if(key==='objects'){
      project.objects??=[];
      const index=project.objects.findIndex(object=>object.id===edit.id);
      if(edit.remove===true){
        if(index<0)throw Error('削除するオブジェクトがありません。');
        project.objects.splice(index,1);
      }else if(index<0)project.objects.push(edit);
      else project.objects[index]=edit;
    }else project[key].push(edit);
    validateProject(project);
  }
  const {data,anchors,buildings}=makePreview(base,project,Number(parameter));
  const buildingText=buildings.map(b=>[b.id,b.source??'-',...b.position,b.angle??0].join(' '));
  const anchorText=anchors.map((a,i)=>[i,a.layer,...a.feet].join(' '));
  const catalogText=objectCatalog.map(a=>[a.id,a.kind,JSON.stringify(a.label)].join(' '));
  const objectText=(project.objects??[]).map(o=>[o.id,o.asset,o.layer,...o.position,o.turn].join(' '));
  await writeFile(join(workspace,'scene.bin'),new Uint8Array(data.buffer));
  await writeFile(join(workspace,'scene.txt'),[buildingText.length,...buildingText,anchorText.length,...anchorText,
    catalogText.length,...catalogText,objectText.length,...objectText].join('\n'));
  await writeFile(join(workspace,'next.json'),JSON.stringify(project,null,2));
}

main().catch(error=>{console.error(error.message);process.exitCode=1;});
