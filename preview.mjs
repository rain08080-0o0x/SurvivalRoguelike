import { layers, visitEditedTerrain } from './terrain-edits.mjs';

export function makePreview(base, project, index) {
  const layer = layers[index];
  if (!layer) throw Error('不明な階層です。');
  const buildings = [...base.buildings].map(([id,position]) => ({id,position}));
  for (const edit of project.buildings)
    if (edit.op === 'copy') buildings.push({id:edit.instance,source:edit.id,position:edit.position,angle:edit.angle});
  const moves=new Map(project.buildings.filter(b=>b.op==='move').map(b=>[b.id,b]));
  for (const b of buildings) if(moves.has(b.id)) {
    b.position=moves.get(b.id).position;
    b.angle=moves.get(b.id).angle;
  }
  const ids = new Map(buildings.map(({id}, i) => [id,i+1]));
  let data = new Float32Array(base.triangles.length*18), count=0;
  const anchors=visitEditedTerrain(base,project,(color,points,kind,id)=>{
    if(points.every(p=>p[1]<layer.low)||points.every(p=>p[1]>layer.high))return;
    if(count+18>data.length){
      const grown=new Float32Array(Math.ceil(data.length*1.25)+18);
      grown.set(data);data=grown;
    }
    for(const p of points){
      data[count++]=p[0];data[count++]=p[1];data[count++]=p[2];
      data[count++]=color;data[count++]=ids.get(id)??0;data[count++]=kind&&kind!=='wall'?1:0;
    }
  });
  return {data:data.slice(0,count),anchors,buildings};
}
