import { emptyProject, layers, validateProject } from './terrain-edits.mjs';
import { objectCatalog, objectAssets } from './object-catalog.mjs';

const $ = id => document.getElementById(id);
const canvas = $('terrain'), marks = $('marks'), ink = marks.getContext('2d');
const status = (text, error = false) => {
  $('status').textContent = text;
  $('status').dataset.error = error;
};
const gl = canvas.getContext('webgl', { antialias: true });
if (!gl) { status('WebGLを初期化できません。', true); throw Error('WebGL unavailable'); }
gl.getExtension('OES_standard_derivatives');
function shader(type, source) {
  const handle = gl.createShader(type);
  gl.shaderSource(handle,source);
  gl.compileShader(handle);
  if (!gl.getShaderParameter(handle,gl.COMPILE_STATUS)) throw Error(gl.getShaderInfoLog(handle));
  return handle;
}
const program = gl.createProgram();
gl.attachShader(program,shader(gl.VERTEX_SHADER,`
  attribute vec3 position;
  attribute float color;
  attribute float building;
  uniform vec3 center,right,up,outward;
  uniform vec2 extent;
  uniform float cameraDistance;
  uniform float selected;
  varying vec3 rgb;
  varying vec3 point;
  void main(){
    vec3 p=position-center;
    point=position;
    float z=dot(p,outward);
    if(cameraDistance>0.0){
      float depth=cameraDistance-z;
      gl_Position=vec4(dot(p,right)/extent.x,dot(p,up)/extent.y,
        (24000.5*depth-24000.0)/(23999.5*cameraDistance),depth/cameraDistance);
    }else gl_Position=vec4(dot(p,right)/extent.x,dot(p,up)/extent.y,-z/12000.0,1.0);
    rgb=mod(floor(color/vec3(65536.0,256.0,1.0)),256.0)/255.0;
    if(selected>0.0 && building==selected)rgb=mix(rgb,vec3(0.4,0.94,0.88),0.52);
  }`));
gl.attachShader(program,shader(gl.FRAGMENT_SHADER,`
  #extension GL_OES_standard_derivatives : enable
  precision highp float;
  varying vec3 rgb;
  varying vec3 point;
  void main(){
    vec3 normal=normalize(cross(dFdx(point),dFdy(point)));
    float light=0.68+0.32*abs(dot(normal,normalize(vec3(0.4,1.0,0.5))));
    gl_FragColor=vec4(rgb*light,1.0);
  }`));
gl.linkProgram(program);
if (!gl.getProgramParameter(program,gl.LINK_STATUS)) throw Error(gl.getProgramInfoLog(program));
gl.useProgram(program);
gl.enable(gl.DEPTH_TEST);
const buffer = gl.createBuffer();
gl.bindBuffer(gl.ARRAY_BUFFER,buffer);
for (const [attribute,count,offset] of [['position',3,0],['color',1,12],['building',1,16]]) {
  const location = gl.getAttribLocation(program,attribute);
  gl.enableVertexAttribArray(location);
  gl.vertexAttribPointer(location,count,gl.FLOAT,false,24,offset);
}
const uniforms = Object.fromEntries(['center','right','up','outward','extent','selected','cameraDistance'].map(
  name => [name,gl.getUniformLocation(program,name)]));

let project = emptyProject(), history = [], revision = 0, previewSequence = 0;
let data = new Float32Array(), metadata = { anchors: [], buildings: [] }, layerIndex = 0;
let yaw = 0.55, pitch = 0.82, span = 1000, center = [...layers[0].focus];
let perspective = true;
let selected = 0, placement = '', road = [];
let movingObject = '';
const measurements={};
function showTiming() {
  const ms=value=>`${value.toFixed(1)} ms`;
  const {preview,exportJob}=measurements;
  const lines=[];
  if(preview)lines.push(`最近の編集・プレビュー ${ms(preview.total)} ｜ 地形準備 ${ms(preview.generation)} ｜ メッシュ更新 ${ms(preview.preview)} ｜ GPU転送呼出 ${ms(preview.upload)}`);
  if(exportJob)lines.push(`ZIP書き出し ${ms(exportJob.total)} ｜ `+
    Object.entries(exportJob.parts).map(([part,value])=>`${part} ${ms(value)}`).join(' ｜ '));
  $('timings').textContent=lines.join('\n');
}
let previewPending = false;
const hints = {
  view:'ドラッグで地形を見回せます。',
  raise:'地面をクリックすると、指定した範囲を盛ります。',
  lower:'地面をクリックすると、指定した範囲を削ります。',
  flatten:'ならしたい場所をクリックします。クリック位置の高さに周辺を近づけます。',
  road:'床を順にクリックして道の経由点を置き、「道を確定」を押します。',
  building:'既存の建物をクリックして選択します。移動と複製では、次に配置先の床をクリックします。',
  checkpoint:'移動する中継地点を選択してから、配置先の床をクリックします。',
  objects:'Assetsを選び、床をクリックして配置します。配置済み一覧から移動・回転・削除できます。',
};
for (const [i,layer] of layers.entries()) $('layer').add(new Option(layer.label,i));

function basis() {
  return {
    right:[Math.cos(yaw),0,-Math.sin(yaw)],
    up:[-Math.sin(yaw)*Math.sin(pitch),Math.cos(pitch),-Math.cos(yaw)*Math.sin(pitch)],
    outward:[Math.sin(yaw)*Math.cos(pitch),Math.sin(pitch),Math.cos(yaw)*Math.cos(pitch)],
  };
}
const dot = (a,b) => a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
const relative = p => [p[0]-center[0],p[1]-center[1],p[2]-center[2]];
const aspect = () => canvas.width / canvas.height;
const cameraDistance = () => span*Math.sqrt(3);
function projectPoint(p, view) {
  const v = relative(p);
  const z=dot(v,view.outward), depth=cameraDistance()-z;
  if (perspective ? depth<0.5 || depth>24000 : Math.abs(z)>12000) return null;
  const scale=perspective?cameraDistance()/depth:1;
  return [dot(v,view.right)*scale/(span*aspect()),dot(v,view.up)*scale/span];
}
function draw() {
  const ratio = Math.min(2,devicePixelRatio);
  const w = Math.max(1,Math.round(canvas.clientWidth*ratio)), h = Math.max(1,Math.round(canvas.clientHeight*ratio));
  if (canvas.width !== w || canvas.height !== h) { canvas.width=w; canvas.height=h; }
  if (marks.width !== w || marks.height !== h) { marks.width=w; marks.height=h; }
  const view = basis();
  gl.viewport(0,0,w,h);
  gl.clearColor(0.20,0.28,0.32,1);
  gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
  for (const key of ['right','up','outward']) gl.uniform3fv(uniforms[key],view[key]);
  gl.uniform3fv(uniforms.center,center);
  gl.uniform2f(uniforms.extent,span*aspect(),span);
  gl.uniform1f(uniforms.cameraDistance,perspective?cameraDistance():0);
  gl.uniform1f(uniforms.selected,selected);
  gl.drawArrays(gl.TRIANGLES,0,data.length/6);
  ink.clearRect(0,0,w,h);
  ink.font = `${13*ratio}px sans-serif`;
  const screen = p => {
    const projected=projectPoint(p,view);
    if(!projected)return null;
    const [x,y] = projected;
    return [(x+1)*w/2,(1-y)*h/2];
  };
  for (const [i,anchor] of metadata.anchors.entries()) {
    if (!checkpointInLayer(i,anchor)) continue;
    const marker=screen(anchor.feet);
    if(!marker)continue;
    const [x,y] = marker;
    ink.fillStyle = '#9ceaff';
    ink.strokeStyle = '#152b36';
    ink.lineWidth = 3*ratio;
    ink.beginPath(); ink.arc(x,y,4*ratio,0,2*Math.PI); ink.fill();
    ink.strokeText(`中継 ${i+1}`,x+7*ratio,y-5*ratio); ink.fillText(`中継 ${i+1}`,x+7*ratio,y-5*ratio);
  }
  for(const object of project.objects??[]){
    if(object.layer!==layerIndex)continue;
    const marker=screen(object.position);
    if(!marker)continue;
    const asset=objectAssets.get(object.asset),[x,y]=marker;
    const chosen=$('placedObjects').value===object.id;
    ink.fillStyle=asset.color;ink.strokeStyle='#152b36';ink.lineWidth=3*ratio;
    ink.beginPath();ink.arc(x,y,(chosen?7:5)*ratio,0,2*Math.PI);ink.fill();
    ink.strokeText(asset.label,x+8*ratio,y-5*ratio);ink.fillText(asset.label,x+8*ratio,y-5*ratio);
  }
  if (road.length) {
    ink.strokeStyle='#ffe2aa'; ink.fillStyle='#ffe2aa'; ink.lineWidth=2*ratio;
    const markers=road.map(screen);
    ink.beginPath();
    for(let i=1;i<markers.length;i++)if(markers[i-1]&&markers[i]){
      ink.moveTo(...markers[i-1]);ink.lineTo(...markers[i]);
    }
    ink.stroke();
    for(const marker of markers)if(marker)ink.fillRect(marker[0]-3*ratio,marker[1]-3*ratio,6*ratio,6*ratio);
  }
}

function checkpointInLayer(index, anchor) {
  return layerIndex === 1 ? index === metadata.anchors.findIndex(a => a.layer === 'forest') :
    layerIndex >= 2 && anchor.layer === ['deep','basins','lake'][layerIndex-2];
}

const worker=new Worker(new URL('./worker.mjs',import.meta.url),{type:'module'});
const pending=new Map();
let nextId=0;
worker.onmessage=({data:{id,result,error}})=>{
  const operation=pending.get(id);
  if(!operation)return;
  pending.delete(id);
  if(error)operation.reject(Error(error));else operation.resolve(result);
};
worker.onerror=()=>{
  for(const operation of pending.values())operation.reject(Error('地形処理を開始できませんでした。'));
  pending.clear();
};
function run(action,layer) {
  return new Promise((resolve,reject)=>{
    const id=++nextId;
    pending.set(id,{resolve,reject});
    worker.postMessage({id,action,project,layer});
  });
}
function download(blob,filename) {
  const url=URL.createObjectURL(blob);
  const anchor=document.createElement('a');anchor.href=url;anchor.download=filename;anchor.click();
  setTimeout(()=>URL.revokeObjectURL(url),1000);
}
async function refresh() {
  const started=performance.now();
  const request = ++previewSequence;
  previewPending = true;
  const saved = $('checkpoint').value;
  try {
    const {data:vertices,anchors,buildings,timing}=await run('preview',layerIndex);
    if (request !== previewSequence) return;
    metadata={anchors,buildings};
    data=vertices;
    $('checkpoint').replaceChildren();
    metadata.anchors.forEach((anchor,i) => {
      if (checkpointInLayer(i,anchor)) $('checkpoint').add(new Option(`中継 ${i+1}`,i));
    });
    if ([...$('checkpoint').options].some(option => option.value === saved)) $('checkpoint').value = saved;
    updatePlacedObjects();
    const upload=performance.now();
    gl.bufferData(gl.ARRAY_BUFFER,data,gl.STATIC_DRAW);
    measurements.preview={...timing,upload:performance.now()-upload,total:performance.now()-started};
    showTiming();
    status(`${layers[layerIndex].label} · ${Math.round(data.length/18).toLocaleString()} 三角形 · 編集 ${revision} 件`);
    draw();
  } catch (error) {
    if (request === previewSequence) status(error.message,true);
  } finally {
    if (request === previewSequence) previewPending = false;
  }
}

function pick(event, floorRule) {
  const rect = canvas.getBoundingClientRect();
  const tx = (event.clientX-rect.left)/rect.width*2-1, ty = 1-(event.clientY-rect.top)/rect.height*2;
  const view = basis();
  const sx = tx*span*aspect(), sy = ty*span;
  const scale=perspective?1/cameraDistance():0;
  const axisX=view.right.map((x,i)=>x+sx*scale*view.outward[i]);
  const axisY=view.up.map((y,i)=>y+sy*scale*view.outward[i]);
  let best = null, depth = -Infinity;
  for (let i = 0; i < data.length; i += 18) {
    const id = data[i+4], solid = data[i+5];
    if (floorRule && (!solid || id)) continue;
    const ax = data[i]-center[0], ay = data[i+1]-center[1], az = data[i+2]-center[2];
    const a = [ax,ay,az];
    const u = [data[i+6]-data[i],data[i+7]-data[i+1],data[i+8]-data[i+2]];
    const v = [data[i+12]-data[i],data[i+13]-data[i+1],data[i+14]-data[i+2]];
    if (floorRule === 'walkable') {
      const nx=u[1]*v[2]-u[2]*v[1], ny=u[2]*v[0]-u[0]*v[2], nz=u[0]*v[1]-u[1]*v[0];
      if (Math.abs(ny) < Math.hypot(nx,ny,nz)*0.72) continue;
    }
    const ux=dot(u,axisX), uy=dot(u,axisY), vx=dot(v,axisX), vy=dot(v,axisY);
    const determinant=ux*vy-uy*vx;
    if (Math.abs(determinant)<1e-7) continue;
    const x=sx-dot(a,axisX), y=sy-dot(a,axisY);
    const b=(x*vy-y*vx)/determinant, c=(ux*y-uy*x)/determinant;
    if (b<0 || c<0 || b+c>1) continue;
    const hit = a.map((value,k) => value+b*u[k]+c*v[k]);
    const d=dot(hit,view.outward);
    const viewDepth=cameraDistance()-d;
    if(perspective ? viewDepth<0.5 || viewDepth>24000 : Math.abs(d)>12000)continue;
    if (d>depth) { depth=d; best={ id, point:hit.map((value,k)=>value+center[k]) }; }
  }
  return best;
}

function hasStandingArea(point) {
  const radius = 0.4/0.075, tolerance = 0.45/0.075;
  for (const [dx,dz] of [[0,0],[radius,0],[-radius,0],[0,radius],[0,-radius]]) {
    const x=point[0]+dx, z=point[2]+dz;
    let supported=false;
    for (let i=0; i<data.length; i+=18) {
      if (!data[i+5] || data[i+4]) continue;
      const ax=data[i], az=data[i+2], bx=data[i+6], bz=data[i+8], cx=data[i+12], cz=data[i+14];
      if (x<Math.min(ax,bx,cx) || x>Math.max(ax,bx,cx) || z<Math.min(az,bz,cz) || z>Math.max(az,bz,cz)) continue;
      const denominator=(bx-ax)*(cz-az)-(cx-ax)*(bz-az);
      if (Math.abs(denominator)<1e-7) continue;
      const u=((x-ax)*(cz-az)-(z-az)*(cx-ax))/denominator;
      const v=((bx-ax)*(z-az)-(bz-az)*(x-ax))/denominator;
      if (u < -1e-6 || v < -1e-6 || u+v > 1+1e-6) continue;
      const y=data[i+1]+u*(data[i+7]-data[i+1])+v*(data[i+13]-data[i+1]);
      if (Math.abs(y-point[1]) <= tolerance) { supported=true; break; }
    }
    if (!supported) return false;
  }
  return true;
}

function change(edit) {
  if (previewPending) return status('プレビューの更新を待ってください。',true);
  const next = structuredClone(project);
  try { edit(next); validateProject(next); }
  catch (error) { status(error.message,true); return false; }
  history.push({project,revision}); if (history.length > 40) history.shift();
  project=next; revision++; refresh();
  return true;
}
function editAt(event) {
  if (previewPending) return;
  const tool = $('tool').value;
  if (tool==='view') return;
  const hit = pick(event,tool==='building'&&!placement ? null :
    ['raise','lower','flatten'].includes(tool) ? 'terrain' : 'walkable');
  if (!hit) return status('この位置に編集対象の面がありません。',true);
  const {point,id} = hit;
  if (tool==='road') {
    point[1]+=Number($('grade').value)/0.075;
    road.push(point); status(`道路の経由点 ${road.length} 個`); draw(); return;
  }
  if(tool==='objects'){
    if(!hasStandingArea(point))return status('オブジェクトを置くには周囲にも床が必要です。',true);
    const asset=$('assets').value, turn=Number($('objectTurn').value);
    if(movingObject){
      const id=movingObject;
      if(change(p=>{p.objects.find(v=>v.id===id).position=point;}))movingObject='';
    }else{
      if(!objectAssets.has(asset))return status('Assetsから配置するものを選んでください。',true);
      change(p=>(p.objects??=[]).push({id:'object:'+crypto.randomUUID(),asset,layer:layerIndex,position:point,turn}));
    }
  } else if (tool==='checkpoint') {
    if ($('checkpoint').value==='') return status('この層に編集対象の中継地点はありません。',true);
    if (!hasStandingArea(point)) return status('中継地点を置くには周囲にも床が必要です。',true);
    const index=Number($('checkpoint').value);
    change(p => { p.checkpoints=p.checkpoints.filter(c=>c.index!==index); p.checkpoints.push({index,position:point}); });
  } else if (tool==='building') {
    if (placement) {
      const selectedBuilding=metadata.buildings[selected-1];
      const edit={id:selectedBuilding.id,op:placement,position:point,angle:Number($('angle').value)};
      if (placement==='copy') {
        edit.id=selectedBuilding.source??selectedBuilding.id;
        edit.instance='copy:'+crypto.randomUUID();
      }
      if (change(p => p.buildings.push(edit))) placement='';
    } else {
      selected=id;
      const building=metadata.buildings[id-1];
      const applied=building && project.buildings.findLast(b=>b.id===building.id&&b.op==='move');
      $('angle').value=applied?.angle??building?.angle??0;
      $('selection').textContent=building ? `建物 ${id} を選択中` : '建物を選択してください。';
      draw();
    }
  } else {
    const amount=Number($('strength').value)/0.075;
    change(p => p.brushes.push({center:point,radius:Number($('radius').value)/0.075,
      amount:tool==='lower'?-amount:amount,mode:tool==='flatten'?'flatten':'raise'}));
  }
}

function resetView() {
  center=[...layers[layerIndex].focus]; span=layerIndex===0?1000:720; yaw=0.55; pitch=0.82; draw();
}
$('layer').onchange=()=>{
  layerIndex=Number($('layer').value); selected=0; placement=''; road=[];
  movingObject='';
  $('selection').textContent='建物を選択してください。';
  resetView(); refresh();
};
$('tool').onchange=()=>{
  const tool=$('tool').value;
  for (const element of document.querySelectorAll('[data-tools]')) element.hidden=!element.dataset.tools.split(' ').includes(tool);
  $('strengthLabel').hidden=tool==='flatten';
  $('hint').textContent=hints[tool]; placement=''; movingObject='';
};
function updateAssets(){
  const search=$('assetSearch').value.trim().toLowerCase(),list=$('assets'),previous=list.value;
  list.replaceChildren();
  for(const [kind,title] of [['enemy','敵'],['mining','採掘'],['facility','店舗の入口'],['model','環境モデル']]){
    const group=document.createElement('optgroup');group.label=title;
    for(const asset of objectCatalog)if(asset.kind===kind&&(asset.label+asset.id).toLowerCase().includes(search))
      group.append(new Option(asset.label,asset.id));
    if(group.children.length)list.append(group);
  }
  if([...list.options].some(option=>option.value===previous))list.value=previous;
}
function updatePlacedObjects(){
  const list=$('placedObjects'),previous=list.value;
  list.replaceChildren();
  for(const [index,object] of (project.objects??[]).entries())if(object.layer===layerIndex)
    list.add(new Option(`${index+1}. ${objectAssets.get(object.asset).label}`,object.id));
  if([...list.options].some(option=>option.value===previous))list.value=previous;
}
$('assetSearch').oninput=updateAssets;
$('placedObjects').onchange=()=>{
  const object=(project.objects??[]).find(value=>value.id===$('placedObjects').value);
  if(object)$('objectTurn').value=object.turn;
  movingObject='';draw();
};
$('moveObject').onclick=()=>{
  if(!$('placedObjects').value)return status('移動するオブジェクトを選んでください。',true);
  movingObject=$('placedObjects').value;status('移動先の床をクリックしてください。');
};
$('turnObject').onclick=()=>{
  const id=$('placedObjects').value;
  if(id)change(p=>{p.objects.find(value=>value.id===id).turn=Number($('objectTurn').value);});
};
$('removeObject').onclick=()=>{
  const id=$('placedObjects').value;
  if(id && change(p=>{p.objects=p.objects.filter(value=>value.id!==id);}))movingObject='';
};
$('clearRoad').onclick=()=>{ road.pop(); draw(); };
$('commitRoad').onclick=()=>{
  if (change(p=>p.roads.push({width:Number($('width').value)/0.075,points:structuredClone(road)}))) { road=[]; draw(); }
};
for (const op of ['move','copy']) $(op).onclick=()=>{
  if (!selected) return status('建物を選択してください。',true);
  placement=op; status('配置先の床をクリックしてください。');
};
$('remove').onclick=()=>{
  if (!selected) return status('建物を選択してください。',true);
  const {id}=metadata.buildings[selected-1];
  if(change(p=>p.buildings.push({id,op:'remove'}))) { selected=0; $('selection').textContent='建物を選択してください。'; }
};
$('rotate').onclick=()=>{
  if (!selected) return status('建物を選択してください。',true);
  const {id,position}=metadata.buildings[selected-1];
  const moved=project.buildings.findLast(b=>b.id===id&&b.op==='move');
  change(p=>p.buildings.push({id,op:'move',position:moved?.position??position,angle:Number($('angle').value)}));
};
$('undo').onclick=()=>{
  if (previewPending || !history.length) return;
  ({project,revision}=history.pop()); refresh();
};
$('resetView').onclick=resetView;
$('projection').onchange=()=>{perspective=$('projection').value==='perspective'; draw();};
$('open').onclick=()=>$('file').click();
$('file').onchange=async()=>{
  try { project=validateProject(JSON.parse(await $('file').files[0].text())); history=[]; revision=0; selected=0; road=[]; refresh(); }
  catch (error) { status(error.message,true); }
  $('file').value='';
};
$('save').onclick=()=>download(new Blob([JSON.stringify(project,null,2)],{type:'application/json'}),'naraku-terrain.json');
$('export').onclick=async()=>{
  const started=performance.now();
  $('export').disabled=true;
  status('描画・衝突・中継地点データを書き出しています…');
  try {
    const {zip,timing}=await run('export');
    download(zip,'naraku-terrain-game.zip');
    measurements.exportJob={parts:timing,total:performance.now()-started};
    showTiming();
    status('ゲーム用ZIPを書き出しました。');
  }
  catch (error) { status(error.message,true); }
  finally { $('export').disabled=false; }
};

let drag=null;
const keys=new Set();
function zoom(delta){span=Math.max(6,Math.min(3200,span*Math.exp(delta)));draw();}
function aim(dx,dy,fly){
  const before=basis().outward;
  yaw-=dx*0.008;
  pitch=Math.max(-1.55,Math.min(1.55,pitch+(fly?-1:1)*dy*0.008));
  if(fly){
    const after=basis().outward,distance=cameraDistance();
    center=center.map((value,i)=>value+(before[i]-after[i])*distance);
  }
}
function fly(time){
  if(drag?.mode!=='fly')return;
  const dt=Math.min(0.05,(time-(drag.time??time))/1000);
  drag.time=time;
  const speed=Math.max(40,span)*dt*(keys.has('ShiftLeft')||keys.has('ShiftRight')?3:0.8);
  const forward=Number(keys.has('KeyW'))-Number(keys.has('KeyS'));
  const strafe=Number(keys.has('KeyD'))-Number(keys.has('KeyA'));
  const vertical=Number(keys.has('KeyE'))-Number(keys.has('KeyQ'));
  if(forward||strafe||vertical){
    const {right,outward}=basis();
    center=center.map((value,i)=>value+speed*(strafe*right[i]-forward*outward[i]+(i===1?vertical:0)));
    draw();
  }
  requestAnimationFrame(fly);
}
window.addEventListener('keydown',event=>{
  if(drag?.mode==='fly' && /^(Key[WASDQE]|Shift(Left|Right))$/.test(event.code)){
    keys.add(event.code);event.preventDefault();
  }
  if(event.code==='KeyF' && selected && canvas.matches(':hover') && !/^(INPUT|SELECT|TEXTAREA)$/.test(event.target.tagName)){
    center=[...metadata.buildings[selected-1].position];span=65;draw();event.preventDefault();
  }
});
window.addEventListener('keyup',event=>keys.delete(event.code));
window.addEventListener('blur',()=>{drag=null;keys.clear();});
canvas.oncontextmenu=event=>event.preventDefault();
canvas.onpointerdown=event=>{
  if (drag || event.button<0 || event.button>2) return;
  event.preventDefault();
  canvas.focus({preventScroll:true});
  canvas.setPointerCapture(event.pointerId);
  const mode=event.button===1?'pan':event.button===0?(event.altKey?'orbit':'edit'):
    event.altKey?'zoom':perspective?'fly':'orbit';
  drag={x:event.clientX,y:event.clientY,mode,button:event.button,distance:0};
  if(mode==='fly')requestAnimationFrame(fly);
};
canvas.onpointermove=event=>{
  if (!drag) return;
  const dx=event.clientX-drag.x, dy=event.clientY-drag.y;
  drag.x=event.clientX; drag.y=event.clientY; drag.distance+=Math.hypot(dx,dy);
  if (drag.distance<4) return;
  if (drag.mode==='orbit'||drag.mode==='fly') aim(dx,drag.button===2?-dy:dy,drag.mode==='fly');
  else if(drag.mode==='zoom')zoom(-dy*0.012);
  else if(drag.mode==='pan') {
    const {right,up}=basis(), units=span*2/canvas.clientHeight;
    center=center.map((value,i)=>value+(-dx*right[i]+dy*up[i])*units);
  }
  draw();
};
canvas.onpointerup=event=>{ if (drag?.mode==='edit'&&drag.distance<4) editAt(event); drag=null;keys.clear(); };
canvas.onpointercancel=()=>{drag=null;keys.clear();};
canvas.addEventListener('wheel',event=>{event.preventDefault();zoom(event.deltaY*0.001);},{passive:false});
new ResizeObserver(draw).observe(canvas);
$('tool').onchange();
updateAssets();
refresh();
