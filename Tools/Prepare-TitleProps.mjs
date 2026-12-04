import {readFile,writeFile} from 'node:fs/promises';
import {join} from 'node:path';
const [source,palettePath,output]=process.argv.slice(2);
if(!output) throw Error('Usage: node Prepare-TitleProps.mjs OBJ-directory palette.rgb output.nmesh');
const palette=await readFile(palettePath);
const side=Math.sqrt(palette.length/3);
if(!Number.isInteger(side)) throw Error('Expected square RGB palette');
const vertices=[];
const placements=[['tent',0,0,0,8],['barrel',3,0,1,5],['box',-3,0,1,5],['workbench',0,0,-3,6],['bucket',2,0,-2,5],['tool-pickaxe',-2,0,-2,6]];
for(const [name,x,y,z,scale] of placements){
 const positions=[],uvs=[],normals=[];
 const text=await readFile(join(source,name+'.obj'),'utf8');
 const faces=[];
 for(const line of text.split(/\r?\n/)){
  const [type,...args]=line.trim().split(/\s+/);
  if(type==='v')positions.push(args.slice(0,3).map(Number));
  if(type==='vt')uvs.push(args.map(Number));
  if(type==='vn')normals.push(args.map(Number));
  if(type==='f') for(let i=1;i<args.length-1;i++)faces.push([args[0],args[i],args[i+1]]);
 }
 const bottom=Math.min(...positions.map(p=>p[1]));
 for(const face of faces)for(const part of face){
  const [pi,ti,ni]=part.split('/').map(v=>Number(v)-1);
  const p=positions[pi], uv=uvs[ti], normal=normals[ni];
  if(!p||!uv||!normal)throw Error('Missing OBJ attributes');
  const px=Math.max(0,Math.min(side-1,Math.floor(uv[0]*side)));
  const py=Math.max(0,Math.min(side-1,Math.floor((1-uv[1])*side)));
  const offset=(py*side+px)*3;
  vertices.push(p[0]*scale+x,(p[1]-bottom)*scale+y,p[2]*scale+z,...normal,
   palette[offset]/255,palette[offset+1]/255,palette[offset+2]/255,1);
 }
}
const count=vertices.length/10;
const data=Buffer.alloc(16+count*44);
data.write('NTTL'); data.writeUInt32LE(1,4);data.writeUInt32LE(count,8);data.writeUInt32LE(count,12);
vertices.forEach((v,i)=>data.writeFloatLE(v,16+4*i));
for(let i=0;i<count;i++)data.writeUInt32LE(i,16+count*40+4*i);
await writeFile(output,data);
console.log(`Prepared ${count/3} triangles from six Kenney props`);
