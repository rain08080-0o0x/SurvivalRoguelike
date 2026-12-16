const sectors = 160;
const widthScale = 1.5;
const depthScale = 2;
export const abyssWorldScale = 5;
const turn = 2 * Math.PI;
const profiles = [
  [2, 57], [0, 55], [-8, 50], [-15, 41], [-18, 41], [-23, 52],
  [-36, 55], [-48, 50], [-55, 36], [-62, 32], [-69, 38], [-77, 54],
  [-91, 53], [-108, 48], [-123, 54], [-140, 48], [-163, 56],
  [-187, 50], [-211, 53], [-244, 92], [-263, 136], [-295, 155],
  [-334, 164], [-369, 161], [-405, 151], [-432, 139],
  [-451, 133], [-474, 122], [-506, 113], [-527, 105], [-552, 104],
];

const rock = [0x64706a, 0x52645a, 0x424f50, 0x323e48, 0x252f3c];
const grass = [0x7f9f59, 0x547a50, 0x365f4e];
const wood = 0x534438;
const roots = 0x4a5747;
const water = 0x8bced4;
const foam = 0xcfece1;
const basinRock = [0x485e55, 0x596a60];
const lakeRock = [0x344d66, 0x4f7086, 0x6b8f9e];
const basinLeaves = [0x526e50, 0x78966b, 0xa7ad78];
const basinWater = [0x397f78, 0x579892, 0x76b0a9];
export const lakeWater = [0x1f425e, 0x346784, 0x51878e];
export const waveCrest = 0x83adb5;
const crystal = [0x74aabf, 0xa9d8e2, 0x5a8fa9];

const sideValleys = [
  { angle: -2.46, row: 6, spread: 0.48, height: 5, reach: 47 },
  { angle: 0.76, row: 8, spread: 0.42, height: 4, reach: 36 },
  { angle: -0.34, row: 20, spread: 0.55, height: 4, reach: 43 },
  { angle: -2.05, row: 28, spread: 0.42, height: 2.3, reach: 53 },
  { angle: 0.52, row: 28, spread: 0.38, height: 2.1, reach: 37 },
];

function sideReach(angle, row) {
  let reach = 0;
  for (const valley of sideValleys) {
    const distance = Math.abs(Math.atan2(Math.sin(angle - valley.angle), Math.cos(angle - valley.angle)));
    const lateral = Math.max(0, 1 - distance / valley.spread);
    const vertical = Math.max(0, 1 - Math.abs(row - valley.row) / valley.height);
    reach += valley.reach * Math.sin(lateral * Math.PI / 2) ** 2 * vertical ** 2;
  }
  return reach;
}

const meadow = [0x879e5c, 0x80965a, 0x788f55, 0x708950, 0x637e4c, 0x587649, 0x4f6c43];
const upperShelves = [232, 218, 179, 151, 136, 106, 56];
const trailSectors = [31, 36, 44, 52, 63, 76, 91, 104];

function trailStation(row) {
  const point = rimPoint(row, trailSectors[row]);
  point[1] += 0.04;
  return point;
}

const lakeHeight = -513 * depthScale;
function lakePoint(column, radius, height) {
    const angle = column * turn / sectors;
    const edge = radius + Math.sin(angle * 5) * 4.5 + Math.cos(angle * 3 + 0.4) * 7.3 + Math.cos(angle * 13) * 2;
    const inlet = edge + 0.84 * sideReach(angle, 28);
    return [Math.cos(angle) * inlet, height, Math.sin(angle) * inlet * 0.87];
}

function makeReefLandings() {
  const shore = lakePoint(25,101*widthScale*1.8+4,lakeHeight+0.68+0.22*Math.sin(25*0.27));
  const dockAngle = 0.9;
  const dockEnd = [42*Math.cos(dockAngle),lakeHeight+2.5,42*Math.sin(dockAngle)];
  const reef = [shore];
  const count = Math.ceil(Math.hypot(shore[0]-dockEnd[0],shore[2]-dockEnd[2])/17);
  for(let k=1;k<count;k++) {
    const t=k/count;
    const sway=9*Math.sin(t*2*Math.PI)+2*Math.sin(t*5*Math.PI);
    const x=shore[0]*(1-t)+dockEnd[0]*t-sway*Math.sin(dockAngle);
    const z=shore[2]*(1-t)+dockEnd[2]*t+sway*Math.cos(dockAngle);
    const h=lakeHeight+1.6+0.7*Math.sin(k*1.4);
    reef.push([x,h,z]);
  }
  return [...reef,dockEnd];
}
export const reefLandings = makeReefLandings();
const lakeShoreStation = ['lake', ...reefLandings[0]];

const terraceCount=8;
function terraceTrailhead() {
  const a=terraceVertex(0,25,0), b=terraceVertex(0,25,1);
  return a.map((v,i)=>v+0.48*(b[i]-v));
}
// Survey stations in descent order, from the rim to the roof of Ido Front.
const descentRoute = [
  ['rim', ...trailStation(0)], ['rim', ...trailStation(4)],
  ['forest', -26.1, -75.19, -35.3], ['shelf', -46, -114.3, -9],
  ['deep', 18, -206, 50], ['deep', 21.97, -278.32, -62.63],
  ['deep', -56, -352, -7], ['deep', 44, -435, 51],
  ['basins', 42, -522, -49], ['basins', ...terraceTrailhead()],
  ['basins', ...terraceVertex(2,25,1)], ['basins', ...terraceVertex(4,25,1)], ['basins', ...terraceVertex(6,25,1)],
  lakeShoreStation, ['lake', -25.71, -1021.43, -30.4], ['lake', 0, -1004.7, 0],
];

function radiusAt(angle, row) {
  if (row < upperShelves.length) {
    return profiles[7][1] * widthScale + sideReach(angle, 7) + 1.4 * upperShelves[row]
      + 3 * Math.sin(angle * 4 + row * 0.36) + 1.8 * Math.cos(angle * 2 - row * 0.48);
  }
  const [, radius] = profiles[row];
  const bend = Math.cos(angle * 2 + row * 0.13) * 4.5;
  const fractures = 2.7 * Math.sin(angle * 7 + row * 0.82) + 1.15 * Math.cos(angle * 17 - row * 1.6);
  const basinWidth = row >= 20 && row <= 24 ? 2.5 : row >= 26 ? 1.8 : 1;
  return basinWidth * (radius * widthScale + sideReach(angle, row) + bend + fractures + 0.67 * Math.sin(angle * 39 + row * 0.9));
}

function rimPoint(row, column, offset = 0) {
  const angle = column * turn / sectors;
  const [height] = profiles[row];
  const radius = radiusAt(angle, row) + offset;
  return [
    radius * Math.cos(angle) + 3 * Math.sin(row * 0.46),
    height * depthScale + (row <= 9 ? 21 : 0) + (row < 7 ? 0.4*(height-profiles[7][0])*depthScale : 0) + (row === 0 ? 0.25 : 1.7) * Math.sin(angle * 3 + row * 0.32),
    radius * Math.sin(angle) * 0.89,
  ];
}

export const basinWalkStart=9;

function poolHeight(tier) {
  return -810+(reefLandings[0][1]+810)*tier/terraceCount;
}
// Alternating shores cross each riser. Water elsewhere stays at the tier's elevation.
function terraceVertex(tier,sector,strip) {
  const steps=[0,0.28,0.57,0.85,0.96,1];
  const t=steps[strip], progress=(tier+t)/terraceCount;
  const a=rimPoint(24,sector), b=lakePoint(sector,101*widthScale*1.8+4,0);
  const theta=sector*turn/sectors;
  const wobble=Math.sin(Math.PI*progress)*(0.028*Math.sin(5*theta+tier*0.37+t*0.37)
    +0.015*Math.cos(9*theta+progress*6));
  const lateral=progress+wobble;
  const lane=(sector+sectors)%80;
  const fade=Math.max(0,Math.min(1,(lane-20)/4,(42-lane)/4));
  let descent=Math.min(1,Math.max(0,(lane-25)/11));
  descent=descent*descent*(3-2*descent);
  if (tier%2) descent=1-descent;
  const blend=[0,0,descent,descent,1,1][strip];
  const natural=strip===5 ? 1 : 0;
  const h=poolHeight(tier)+(poolHeight(tier+1)-poolHeight(tier))*(natural+(blend-natural)*fade);
  return [a[0]+(b[0]-a[0])*lateral,h,a[2]+(b[2]-a[2])*lateral];
}
export function basinDescent() {
  const route=[];
  for(let tier=0;tier<terraceCount;tier++) {
    const start=tier%2 ? 36 : 25, end=tier%2 ? 25 : 36;
    for(const strip of [0,1]) route.push(terraceVertex(tier,start,strip));
    for(let j=0;j<=11;j++) {
      const sector=start+(end-start)*j/11, a=terraceVertex(tier,sector,2), b=terraceVertex(tier,sector,3);
      route.push(a.map((v,k)=>(v+b[k])/2));
    }
    for(const strip of [3,4,5]) route.push(terraceVertex(tier,end,strip));
  }
  route[0]=terraceTrailhead();
  route[route.length-1]=reefLandings[0];
  return route.map(p=>p.map(worldCoordinate));
}

export function worldCoordinate(value, axis) {
  const stretch = axis === 1 ? Math.min(334, Math.max(0, -154 - value)) * 0.55 : 0;
  const basinTop = profiles[19][0] * depthScale;
  const basinBottom = profiles[25][0] * depthScale;
  const shortening = axis === 1 ? 0.22 * Math.min(basinTop - basinBottom, Math.max(0, basinTop - value)) : 0;
  return (value - stretch + shortening) * abyssWorldScale;
}

function rimTop(column, offset) {
  const p = rimPoint(0, column, offset);
  p[1] += offset * (0.012 + Math.sin(column * 0.52) * 0.005);
  return p;
}

const riverLip = rimPoint(0, 26, -3.2);
function riverSection(step) {
  const t = step / 32;
  const offset = 27 * (1 - t);
  const center = 26 + Math.sin(t * turn) * 1.25 + Math.sin(t * turn * 2) * 0.28;
  const width = 0.82 + 0.33 * Math.sin(t * Math.PI) + 0.18 * Math.sin(t * turn * 2);
  const level = riverLip[1] + 0.6 * (1 - t) + [0.28, 0.56, 0.78].reduce((drop, sill) =>
    drop + 0.43 * (1 - Math.tanh((t - sill) * 34)), 0);
  const sample = (sector, rise) => {
    const p = rimTop(sector, offset);
    p[1] = level + rise;
    return p;
  };
  return [rimTop(21, offset), sample(center - width - 1.55, 0.95),
    sample(center - width - 0.7, 0.88), sample(center - width, 0.12),
    sample(center - width * 0.56, -0.26), sample(center + width * 0.35, -0.34),
    sample(center + width, 0.14), sample(center + width + 0.22, 2.8),
    rimTop(31, offset)];
}

export function riverFoamPoint(progress, lane) {
  const bank = riverSection(progress * 32);
  const p = bank[4].map((v, axis) => v + (bank[5][axis] - v) * lane);
  p[1] = bank[3][1] - 0.05;
  return p.map(worldCoordinate);
}

export function createAbyssTerrain(walk, fallStreams = []) {
  let collision = null;
  let building = null;
  const surfaces = new Map();
  function triangle(color, a, b, c) {
    if (walk?.capture) {
      walk.capture(color, [a, b, c].map(p => p.map(worldCoordinate)), collision, building);
      return;
    }
    if (!surfaces.has(color)) surfaces.set(color, []);
    surfaces.get(color).push(...a, ...b, ...c);
    if (walk && collision) walk.add(collision, a.map(worldCoordinate), b.map(worldCoordinate), c.map(worldCoordinate));
  }

  function quad(color, a, b, c, d) {
    triangle(color, a, b, c);
    triangle(color, a, c, d);
  }

  // Interpolate trail edges on the ground triangles so the visible path follows the collision surface.
  function paintTrail(corners, halfWidth, color) {
    const previousCollision = collision;
    collision = null;
    for (let polygon of [[corners[0], corners[1], corners[2]], [corners[0], corners[2], corners[3]]]) {
      for (const sign of [-1, 1]) {
        const clipped = [];
        for (let j = 0; j < polygon.length; j++) {
          const [a, u] = polygon[j], [b, v] = polygon[(j + 1) % polygon.length];
          const inside = sign * u <= halfWidth;
          if (inside) clipped.push([a, u]);
          if (inside === (sign * v <= halfWidth)) continue;
          const t = (sign * halfWidth - u) / (v - u);
          clipped.push([a.map((value, axis) => value + t * (b[axis] - value)), sign * halfWidth]);
        }
        polygon = clipped;
      }
      const raised = polygon.map(([p]) => [p[0], p[1] + 0.045, p[2]]);
      for (let j = 2; j < raised.length; j++) triangle(color, raised[0], raised[j-1], raised[j]);
    }
    collision = previousCollision;
  }

  const townGround=new Map(), townSurface=[];
  function recordGround(a,b,c,d) {
    const corners=[a,b,c,d];
    const xs=corners.map(p=>Math.floor(p[0]/24)), zs=corners.map(p=>Math.floor(p[2]/24));
    for (let x=Math.min(...xs);x<=Math.max(...xs);x++) for (let z=Math.min(...zs);z<=Math.max(...zs);z++) {
      const key=x+','+z;
      if (!townGround.has(key)) townGround.set(key,[]);
      townGround.get(key).push([a,b,c],[a,c,d]);
    }
  }
  function groundAt(x,z) {
    const faces=townGround.get(Math.floor(x/24)+','+Math.floor(z/24)) || [];
    for (const [a,b,c] of faces) {
      const bx=b[0]-a[0], bz=b[2]-a[2], cx=c[0]-a[0], cz=c[2]-a[2];
      const den=bx*cz-bz*cx;
      const u=((x-a[0])*cz-(z-a[2])*cx)/den, v=(bx*(z-a[2])-bz*(x-a[0]))/den;
      if (u>=-1e-6 && v>=-1e-6 && u+v<=1.000001) return a[1]+u*(b[1]-a[1])+v*(c[1]-a[1]);
    }
    return NaN;
  }
  const stoneShades = [0xaea391,0x9f998a,0xb7ae9e,0x969185,0xa59d8d];

  function noise(seed) {
    const n=Math.sin(seed*127.1+31.7)*43758.5453;
    return n-Math.floor(n);
  }
  // Independent widths and drops allow one deep bowl beside a staircase of small shelves.
  function divides(count,seed) {
    const cuts=[0];
    for(let i=0;i<count;i++) cuts.push(cuts[i]+0.35+1.6*noise(seed+i));
    return cuts.map(v=>v/cuts[count]);
  }
  function catchments(edges,minSteps,range,seed) {
    return edges.slice(0,-1).map((start,i)=>{
      const key=seed+i*79, count=minSteps+Math.floor(noise(key)*range);
      return {start,end:edges[i+1],widths:divides(count,key+10),drops:divides(count,key+38),key};
    });
  }
  const bluffs=catchments([0,9,26,37,61,69,84,103,124,132,149,160],1,5,931);
  function bluffPoint(row,sector,t) {
    const a=rimPoint(row,sector), b=rimPoint(row+1,sector);
    const point=a.map((v,k)=>v+t*(b[k]-v));
    const grade=t+0.25*(t*t*(3-2*t)-t);
    point[1]=a[1]+grade*(b[1]-a[1]);
    const trail=trailSectors[row]+t*(trailSectors[row+1]-trailSectors[row]);
    const away=Math.min(1,Math.max(0,(Math.abs(sector-trail)-2)/4));
    const s=sector%sectors, valley=bluffs.find(v=>s<v.end);
    const u=(s-valley.start)/(valley.end-valley.start), depth=(row-5+t)/2;
    const envelope=Math.sin(Math.PI*depth), core=Math.min(1,4*Math.sin(Math.PI*u));
    const warp=envelope*(0.08*Math.sin(s*0.31+valley.key)+0.12*Math.cos(u*Math.PI+depth*3));
    const v=Math.min(1,Math.max(0,depth+core*warp));
    const k=valley.widths.findIndex((limit,j)=>j>0 && v<=limit)-1;
    const f=(v-valley.widths[k])/(valley.widths[k+1]-valley.widths[k]);
    const lip=Math.min(1,Math.max(0,(f-0.45-noise(valley.key+k)*0.29)/0.17));
    const tread=valley.drops[k]+(valley.drops[k+1]-valley.drops[k])*(0.13*f+0.87*lip);
    const top=rimPoint(5,sector), bottom=rimPoint(7,sector);
    const cut=depth+(tread-depth)*core-0.13*envelope*(1-core);
    point[1]+=away*(top[1]+(bottom[1]-top[1])*cut-point[1]);
    for(const axis of [0,2]) point[axis]+=away*envelope*(bottom[axis]-top[axis])*
      (0.12*Math.sin(sector*turn/sectors*5)+0.07*Math.cos(sector*turn/sectors*11+depth*3));
    if(row===5) {
      const deck=rimPoint(4,trailSectors[4]);
      const blend=Math.max(0,Math.min(1,(39-Math.hypot(point[0]-deck[0],point[2]-deck[2]))/32));
      point[1]+=(deck[1]-point[1])*blend;
    }
    return point;
  }
  function districtWear(column, depth) {
    const distance = Math.min(Math.abs(column-50), sectors-Math.abs(column-50));
    return Math.max(0,Math.min(1,1-distance/24 + depth*0.035));
  }
  function pave(a,b,c,d,wear,seed) {
    const span = (u,v) => a.map((n,k) => u >= v
      ? n + u*(b[k]-n) + v*(c[k]-b[k])
      : n + v*(d[k]-n) + u*(c[k]-d[k]));
    const cols = Math.max(1,Math.round(Math.hypot(a[0]-b[0],a[2]-b[2])/2.3));
    const rows = Math.max(1,Math.round(Math.hypot(a[0]-d[0],a[2]-d[2])/1.6));
    const previous = collision;
    collision = null;
    for (let j=0;j<rows;j++) {
      const stagger=(j%2)*0.5;
      for (let i=0;i<cols+stagger;i++) {
        const hash=(seed*71+i*47+j*31+i*j*17)%101;
        if (hash<wear*29) continue;
        const left=(Math.max(0,i-stagger)+0.045)/cols;
        const right=(Math.min(cols,i+1-stagger)-0.045)/cols;
        const lo=(j+0.06)/rows, hi=(j+0.94)/rows;
        const corners=[span(left,lo),span(right,lo),span(right,hi),span(left,hi)];
        for (const p of corners) p[1]+=0.085;
        quad(stoneShades[hash%stoneShades.length],...corners);
      }
    }
    collision = previous;
  }

  const forestOpening = { row: 9, column: 0, width: sectors };
  // Two mouths per tunnel; an arcing gallery runs behind the intervening wall.
  const tunnels = [[12, 4, 22], [13, 103, 124], [14, 10, 28], [15, 53, 75],
    [16, 125, 145], [17, 30, 49], [18, 86, 108]];
  const mouths = tunnels.flatMap(([row, start, end]) =>
    [start, end].map(column => ({ row, column, width: 2 })));
  const entrances = [];
  const basinCaveRow = 17, basinCaveColumn = 9;
  const basinExitRow = 23, basinExitColumn = 24;
  for (let row=12;row<=18;row++) {
    const count = row === 12 ? 6 : 5;
    for (let n=0;n<count;n++) {
      let column = (row*19 + Math.floor(n*sectors/count)) % (sectors-3);
      while (mouths.some(m=>m.row===row && Math.abs(m.column-column)<5)) column=(column+1)%(sectors-3);
      entrances.push({row,column,width:2,inset:8+(row*7+n*11)%16});
    }
  }
  function cavePoint(row,sector,floor,inset=0) {
    const base = rimPoint(row+1,sector,inset);
    const top = rimPoint(row,sector,inset);
    const headroom = 28 / (worldCoordinate(base[1]+1,1)-worldCoordinate(base[1],1));
    const t = floor ? 0 : headroom/(top[1]-base[1]);
    return base.map((v,i)=>v+t*(top[i]-v));
  }
  function mouthScale(row,column) {
    const a = cavePoint(row,column,1), b = cavePoint(row,column+2,1);
    return Math.min(1, 6.3 / Math.hypot(a[0]-b[0],a[2]-b[2]));
  }
  for (const {row,column,width} of [...entrances,...mouths]) {
    const scale = mouthScale(row,column);
    for (const sign of [-1,1]) {
      const outer = column+1+sign, inner = column+1+sign*scale;
      collision = 'wall';
      quad(rock[2],cavePoint(row,outer,0),cavePoint(row,inner,0),cavePoint(row,inner,1),cavePoint(row,outer,1));
    }
    collision = 'terrain';
    for(let c=column;c<column+width;c++) {
      quad(rock[2],rimPoint(row,c),rimPoint(row,c+1),cavePoint(row,c+1,0),cavePoint(row,c,0));
    }
  }
  for (let row = 0; row < profiles.length - 1; row++) {
    collision = 'terrain';
    const rowEntrances = [...entrances, ...mouths, forestOpening].filter((hole) => hole.row === row);
    const edges = new Set(rowEntrances.flatMap(({ column, width }) => [column, column + width]));
    for (let column = 0; column < sectors; column++) {
      if (row>=24 || (row===10 && column>=88 && column<92)) continue;
      if (rowEntrances.some((hole) => column >= hole.column && column < hole.column + hole.width)) continue;
      const tone = Math.min(4, Math.floor(row / 4.5));
      const color = [1, 2, 5, 7, 8].includes(row)
        ? grass[(column * 13 + row) % 9 === 0 ? 2 : row < 5 ? 0 : 1]
        : rock[Math.min(4, tone + ((column + row * 9) % 13 < 3 ? 1 : 0))];
      let wallColor = color;
      if (row >= 19 && row <= 24) wallColor = basinRock[(column + row) % 5 === 0 ? 1 : 0];
      if (row >= 25) wallColor = lakeRock[(column + row * 2) % 7 < 2 ? 1 : 0];
      const bluff=row===5 || row===6;
      const steps = bluff ? 24 : row < 7 ? 8 : 4;
      const face = (sector, step) => {
        const end = step / steps;
        if(bluff) return bluffPoint(row,sector,end);
        const ripple = row < 7 || step === 0 || step === steps || edges.has(sector) ? 0
          : (Math.sin(sector * 0.7 + row * 2 + step) * 1.3 - (step === 2 ? 1.5 : 0));
        const a = rimPoint(row, sector, ripple);
        const b = rimPoint(row + 1, sector, ripple);
        const p = a.map((value, axis) => value + (b[axis] - value) * end);
        if (row < 7) {
          const grade = end + 0.25 * (end * end * (3 - 2 * end) - end);
          p[1] = a[1] + (b[1] - a[1]) * grade;
        }
        // Ease the ground into the two trailhead decks, including the neighbouring row.
        if (row < 6) {
          const station = row < 2 ? 0 : 4;
          const center = rimPoint(station,trailSectors[station]);
          const distance = Math.hypot(p[0]-center[0],p[2]-center[2]);
          const blend = Math.max(0, Math.min(1, (39-distance)/32));
          p[1] += (center[1] - p[1]) * blend;
        }
        return p;
      };
      for (let step = 0; step < steps; step++) {
        const shade = step === 2 && (column + row) % 13 < 9 && row > 9 && row < 19
          ? rock[Math.min(4, tone + 1)] : wallColor;
        const a = face(column, step), b = face(column + 1, step);
        const c = face(column + 1, step + 1), d = face(column, step + 1);
        if (row === basinExitRow && column >= basinExitColumn &&
            column < basinExitColumn + 2 && step === steps - 1) {
          const aboveMouth = (top, bottom) => {
            const floorY = poolHeight(0);
            const t = Math.max(0, Math.min(1, (floorY + 10 - bottom[1]) / (top[1] - bottom[1])));
            return bottom.map((v, k) => v + (top[k] - v) * t);
          };
          quad(shade, a, b, aboveMouth(b, c), aboveMouth(a, d));
          continue;
        }
        if (row >= 7) { quad(shade, a, b, c, d); continue; }
        const progress = row + (step + 0.5) / steps;
        const variation = 0.55 * Math.sin(column * 0.21) + 0.28 * Math.cos(column * 0.45 + progress);
        const vegetation = Math.min(6, Math.max(0, Math.floor(progress + variation)));
        if (row<6) recordGround(a,b,c,d);
        if (row<5) townSurface.push({corners:[a,b,c,d],shade:meadow[vegetation]});
        else quad(bluff && Math.abs(c[1]-b[1])>0.65*Math.hypot(c[0]-b[0],c[2]-b[2]) ? rock[1] : meadow[vegetation], a, b, c, d);
        // Clip the path to the same two triangles used for footing.
        const sectorAt = k => trailSectors[row] + (trailSectors[row+1]-trailSectors[row]) * k / steps;
        const start = sectorAt(step), end = sectorAt(step+1);
        const halfWidth = 3.6 / (radiusAt(column * turn/sectors, row) * turn/sectors);
        if (column+1 < start-halfWidth || column > end+halfWidth) continue;
        paintTrail([[a,column-start],[b,column+1-start],[c,column+1-end],[d,column-end]], halfWidth, 0xa09470);
        if (row<5 && column===Math.floor(start)) {
          const edge = (sector,k) => {
            const left=Math.floor(sector), fraction=sector-left;
            const p=face(left,k), q=face(left+1,k);
            return p.map((v,i)=>v+fraction*(q[i]-v));
          };
          pave(edge(start-halfWidth,step),edge(start+halfWidth,step),
            edge(end+halfWidth,step+1),edge(end-halfWidth,step+1),
            districtWear(start,row),column+step);
        }
      }
    }
  }

  collision = null;
  // Keep the two walkable shores; each intervening bay has its own succession of pools.
  for(let sector=0;sector<sectors;sector++) {
    collision='terrain';
    quad(basinRock[0],rimPoint(24,sector),rimPoint(24,sector+1),
      terraceVertex(0,sector+1,0),terraceVertex(0,sector,0));
    if(sector%80<20 || sector%80>=42) continue;
    for(let tier=0;tier<terraceCount;tier++) {
      for(let strip=0;strip<5;strip++) {
        const a=terraceVertex(tier,sector,strip), b=terraceVertex(tier,sector+1,strip);
        const c=terraceVertex(tier,sector+1,strip+1), d=terraceVertex(tier,sector,strip+1);
        collision='terrain';
        quad(lakeRock[2],a,b,c,d);
      }
    }
  }
  const bays=[
    ...catchments([42,54,63,84,100],3,7,203),
    ...catchments([122,141,151,168,180],3,7,803)
  ];
  function bayPoint(sector,t,y) {
    const a=rimPoint(24,sector%sectors), b=lakePoint(sector%sectors,101*widthScale*1.8+4,0);
    return [a[0]+t*(b[0]-a[0]),y,a[2]+t*(b[2]-a[2])];
  }
  function baySection(bay,sector) {
    const u=(sector-bay.start)/(bay.end-bay.start);
    const section=[];
    const count=bay.widths.length-1;
    for(let k=0;k<count;k++) {
      const bend=v=>v+Math.sin(Math.PI*v)*(0.11*Math.sin(5*u+v*3+bay.key)
        +0.065*Math.cos(10*u-v*2+bay.key));
      const left=bend(bay.widths[k]),right=bend(bay.widths[k+1]);
      const level=poolHeight(bay.drops[k]*terraceCount);
      const island=Math.max(0,1-Math.abs(u-noise(bay.key+k*17))*7);
      const rockRise=island*island*Math.min(6,(1-bay.drops[k])*12);
      for(const f of [0,0.42,0.9]) {
        const t=left+(right-left)*f;
        section.push({t,p:bayPoint(sector,t,level+(f===0 ? 0 : rockRise)),shelf:k,wet:island===0});
      }
    }
    section.push({t:1,p:bayPoint(sector,1,poolHeight(terraceCount)),shelf:count,wet:false});
    return section;
  }
  function ridgeSection(sector) {
    if ([42,100,122,180].includes(sector)) {
      const section=[];
      for(let tier=0;tier<terraceCount;tier++) for(let strip=0;strip<5;strip++) {
        section.push({t:(tier+[0,0.28,0.57,0.85,0.96][strip])/terraceCount,
          p:terraceVertex(tier,sector%sectors,strip)});
      }
      section.push({t:1,p:terraceVertex(terraceCount-1,sector%sectors,5)});
      return section;
    }
    return Array.from({length:13},(_,j)=>{
      const t=j/12;
      return {t,p:bayPoint(sector,t,poolHeight(t*terraceCount)+
        Math.sin(t*Math.PI)*(12+7*Math.cos(t*9+sector)))};
    });
  }
  function joinRidge(a,b) {
    // Triangulate unequal terrace counts against a common bedrock ridge.
    collision='terrain';
    let i=0,j=0;
    while(i+1<a.length || j+1<b.length) {
      if(j+1===b.length || (i+1<a.length && a[i+1].t<=b[j+1].t)) {
        triangle(lakeRock[1],a[i].p,b[j].p,a[i+1].p);
        i++;
      } else {
        triangle(lakeRock[0],a[i].p,b[j].p,b[j+1].p);
        j++;
      }
    }
  }
  for(const bay of bays) {
    let prev=baySection(bay,bay.start+1);
    joinRidge(ridgeSection(bay.start),prev);
    for(let sector=bay.start+2;sector<bay.end;sector++) {
      const next=baySection(bay,sector);
      for(let j=0;j+1<prev.length;j++) {
        const a=prev[j],b=next[j],c=next[j+1],d=prev[j+1];
        const spill=a.shelf!==d.shelf, wet=a.wet && b.wet;
        collision='terrain';
        quad(lakeRock[spill ? 0 : 1],a.p,b.p,c.p,d.p);
        if (!wet) continue;
        collision=null;
        const waterline=p=>[p[0],p[1]+0.14,p[2]];
        quad(spill ? 0x91cbd0 : a.shelf%2 ? 0x578c89 : 0x497f81,
          ...[a,b,c,d].map(v=>waterline(v.p)));
        if(spill && (sector+j)%9===0) fallStreams.push([waterline(a.p).map(worldCoordinate),
          waterline(d.p).map(worldCoordinate)]);
      }
      prev=next;
    }
    joinRidge(prev,ridgeSection(bay.end));
  }
  collision=null;
  const galleries = [];
  for (const [row, start, end] of tunnels) {
    const joinsLowerGallery = row === 12 || row === 13 || row === 16 || row === 17;
    function portal(step) {
      const t = step / 24;
      const center = start + 1 + (end - start) * (1 - Math.cos(Math.PI * t)) / 2;
      const reach = 22 * Math.sin(Math.PI * t);
      const slice = [];
      for (const lower of [0, 1]) {
        for (let j = 0; j <= 4; j++) {
          const offset = j - 2;
          const scale = (1-t)*mouthScale(row,start)+t*mouthScale(row,end);
          slice.push(cavePoint(row, center + offset * 0.5 * scale * Math.cos(Math.PI * t), lower,
            reach - offset * 2.4 * Math.sin(Math.PI * t)));
        }
      }
      return slice;
    }
    let a = portal(0);
    for (let step = 1; step <= 24; step++) {
      const b = portal(step);
      for (let j = 0; j < 4; j++) {
        collision = 'wall';
        quad(rock[2], a[j], b[j], b[j + 1], a[j + 1]);
        collision = 'floor';
        quad(rock[3], a[j + 5], b[j + 5], b[j + 6], a[j + 6]);
      }
      collision = 'wall';
      for (const j of [0, 4]) {
        if (joinsLowerGallery && j === 0 && step > 11 && step <= 14) continue;
        quad(rock[3], a[j], b[j], b[j + 5], a[j + 5]);
      }
      a = b;
    }
    if (joinsLowerGallery) {
      const a = portal(11), b = portal(14);
      galleries.push([a[5], b[5], b[0], a[0]]);
    }
  }
  // Join pairs of cave mouths at different heights behind the face of the Great Fault.
  for (let i = 0; i < galleries.length; i += 2) {
    const source = galleries[i], target = galleries[i+1];
    const end = [target[1], target[0], target[3], target[2]];
    const middle = frame => frame[0].map((v,k) => (v + frame[1][k])/2);
    const a = middle(source), b = middle(end);
    const angle = Math.atan2(a[2]/0.89,a[0]);
    const delta = Math.atan2(b[2]/0.89,b[0]) - angle;
    function galleryCenter(t) {
      const ease = t*t*(3-2*t);
      const theta = angle + Math.atan2(Math.sin(delta),Math.cos(delta))*ease;
      const radius = (1-t)*Math.hypot(a[0],a[2]/0.89) + t*Math.hypot(b[0],b[2]/0.89)
        + 48*Math.sin(Math.PI*t);
      return [radius*Math.cos(theta),a[1]+(b[1]-a[1])*ease,radius*Math.sin(theta)*0.89];
    }
    let previous = source;
    for (let step = 1; step <= 72; step++) {
      const t = step / 72, center = galleryCenter(t);
      const before = galleryCenter(t-0.001), after = galleryCenter(t+0.001);
      const dx = after[0]-before[0], dz = after[2]-before[2], length = Math.hypot(dx,dz);
      const next = source.map((p,k) => {
        const side = k === 1 || k === 2 ? 1 : -1;
        const width = side * (5 + Math.sin(t*Math.PI*4)**2);
        const floor = [center[0]-width*dz/length, center[1]+(k>1 ? 10 : 0), center[2]+width*dx/length];
        const blend = Math.min(1,t*10,(1-t)*10);
        const mouth = t < 0.5 ? source[k] : end[k];
        const origin = t < 0.5 ? a : b;
        return floor.map((v,j)=>v*blend+(center[j]+mouth[j]-origin[j])*(1-blend));
      });
      for (let side=0; side<4; side++) {
        const other = (side+1)%4;
        collision = side === 0 ? 'floor' : 'wall';
        quad(rock[side === 0 ? 2 : 3],previous[side],previous[other],next[other],next[side]);
      }
      previous = next;
    }
  }

  let faultExit;
  for (const { row, column, width, inset } of entrances) {
    const sections = inset >= 30
      ? [[0, 0, 1, 0], [0.28, 0.4, 0.82, 2], [0.58, 2.4, 1.16, 5], [1, 4.2, 0.78, 8]]
      : [[0, 0, 1, 0], [1, 0, 0.86, 2]];
    function passage(step, sector, floor) {
      const [fraction, bend, scale, rise] = sections[step];
      const center = column + width / 2;
      const p = cavePoint(row, center + (sector - center) * scale * mouthScale(row,column) + bend, floor, inset * fraction);
      p[1] += rise;
      if (row === basinCaveRow && column === basinCaveColumn)
        p[1] += cavePoint(row,center,1)[1] - cavePoint(row,center,1,inset*fraction)[1] - rise - fraction*0.7;
      return p;
    }
    for (let step = 0; step < sections.length - 1; step++) {
      for (let i = column; i < column + width; i++) {
        collision = 'wall';
        quad(rock[step ? 3 : 2], passage(step, i, 0), passage(step, i + 1, 0),
          passage(step + 1, i + 1, 0), passage(step + 1, i, 0));
        collision = 'floor';
        quad(rock[step ? 4 : 3], passage(step, i + 1, 1), passage(step, i, 1),
          passage(step + 1, i, 1), passage(step + 1, i + 1, 1));
      }
      collision = 'wall';
      for (const edge of [column, column + width]) {
        quad(rock[3], passage(step, edge, 0), passage(step + 1, edge, 0),
          passage(step + 1, edge, 1), passage(step, edge, 1));
      }
    }
    const back = sections.length - 1;
    if (row === basinCaveRow && column === basinCaveColumn) {
      const start = [passage(back,column,1), passage(back,column+width,1)];
      const end = [terraceVertex(0,basinExitColumn+2,0), terraceVertex(0,basinExitColumn,0)];
      const center = points => points[0].map((v,k)=>(v+points[1][k])/2);
      const a = center(start), b = center(end);
      const radial = ([x,,z]) => Math.atan2(z/0.89, x);
      const r = ([x,,z]) => Math.hypot(x,z/0.89);
      const bearing = radial(a), endBearing = radial(b);
      const position = t => {
        const radius = r(a)*(1-t)+r(b)*t+350*Math.sin(Math.PI*t);
        const ease = t*t*(3-2*t);
        const angle = bearing+(endBearing-bearing)*ease+0.24*Math.sin(Math.PI*t)**2;
        return [radius*Math.cos(angle),a[1]+(b[1]-a[1])*t,radius*Math.sin(angle)*0.89];
      };
      const stations = Array.from({length:97}, (_, i) => position(i/96));
      const distances = [0];
      for (let i=1;i<stations.length;i++) {
        const p=stations[i-1], q=stations[i];
        distances.push(distances[i-1]+Math.hypot(q[0]-p[0],q[2]-p[2]));
      }
      const startY=worldCoordinate(a[1],1), endY=worldCoordinate(b[1],1);
      const descentStart=280;
      let previous = [...start, passage(back,column,0), passage(back,column+width,0)];
      for (let i=1;i<stations.length;i++) {
        const c=stations[i], p=stations[i-1], q=stations[Math.min(i+1,stations.length-1)];
        const len=Math.hypot(q[0]-p[0],q[2]-p[2]), dx=-(q[2]-p[2])/len, dz=(q[0]-p[0])/len;
        // Keep the entrance level until it clears the shelf, then use a constant grade after world scaling.
        const descent=Math.max(0,distances[i]-descentStart)/(distances.at(-1)-descentStart);
        const worldY=startY+(endY-startY)*descent;
        let low=b[1], high=a[1];
        for (let iteration=0;iteration<32;iteration++) {
          const y=(low+high)/2;
          if (worldCoordinate(y,1)<worldY) low=y;
          else high=y;
        }
        c[1]=i===stations.length-1 ? b[1] : (low+high)/2;
        const t=i/(stations.length-1);
        const mouth=t<0.5 ? start : end, midpoint=t<0.5 ? a : b;
        const reverse=(mouth[1][0]-mouth[0][0])*dx+(mouth[1][2]-mouth[0][2])*dz<0;
        const blend=Math.min(1,t*12,(1-t)*12);
        const next=[-1,1,-1,1].map((sign, k)=>{
          const edge=mouth[(k%2) ^ Number(reverse)];
          return [
            c[0]+blend*sign*4*dx+(1-blend)*(edge[0]-midpoint[0]),
            c[1]+(k>=2 ? 10 : 0)+(1-blend)*(edge[1]-midpoint[1]),
            c[2]+blend*sign*4*dz+(1-blend)*(edge[2]-midpoint[2]),
          ];
        });
        if (i===1 && reverse) previous=[previous[1],previous[0],previous[3],previous[2]];
        for (const [u,v] of [[0,1],[1,3],[3,2],[2,0]]) {
          collision=u===0 ? 'floor' : 'wall';
          quad(rock[u===0 ? 3 : 2],previous[u],previous[v],next[v],next[u]);
        }
        previous=next;
      }
      continue;
    }
    if(row===12 && !faultExit) {
      const floor=[passage(back,column,1),passage(back,column+width,1)];
      faultExit={floor,frame:[...floor,passage(back,column,0),passage(back,column+width,0)]};
      continue;
    }
    for (let i = column; i < column + width; i++) {
      quad(0x161f2a, passage(back, i, 0), passage(back, i + 1, 0),
        passage(back, i + 1, 1), passage(back, i, 1));
    }
  }

  collision = 'terrain';
  for (const { row, column, width } of entrances) {
    for (let i = column - 2; i < column + width + 3; i++) {
      const a = rimPoint(row + 1, i - 0.2, 0.15);
      const b = rimPoint(row + 1, i + 0.8, 0.15);
      const c = rimPoint(row + 1, i + 0.8, -3.1);
      const d = rimPoint(row + 1, i - 0.2, -3.1);
      c[1] += 0.18;
      d[1] += 0.18;
      quad(rock[2], a, b, c, d);
      quad(rock[3], d, c, [c[0] * 1.014, c[1] - 1.5, c[2] * 1.014],
        [d[0] * 1.014, d[1] - 1.5, d[2] * 1.014]);
    }
  }

  for (let column = 0; column < sectors; column++) {
    if (column >= 21 && column < 31) continue;
    if (column >= 31 && column < 45) {
      const corners=[rimTop(column,0),rimTop(column,61),rimTop(column+1,61),rimTop(column+1,0)];
      recordGround(...corners);
      quad(0x817e63,...corners);
      continue;
    }
    quad(grass[column % 7 === 0 ? 1 : 0],
      rimTop(column, 0), rimTop(column, 27), rimTop(column + 1, 27), rimTop(column + 1, 0));
  }

  // Oriented footprints include foundations, eaves and shop awnings.
  const occupied = [], rightsOfWay = [], roofs=[];
  function footprint(x,z,ux,uz,w,d) {
    return {x,z,ux,uz,w,d};
  }
  function overlaps(a,b,gap=0) {
    const dx=a.x-b.x, dz=a.z-b.z;
    const cw=Math.abs(a.ux*b.ux+a.uz*b.uz), sw=Math.abs(a.ux*b.uz-a.uz*b.ux);
    return Math.abs(dx*a.ux+dz*a.uz)<a.w+b.w*cw+b.d*sw+gap &&
      Math.abs(dz*a.ux-dx*a.uz)<a.d+b.d*cw+b.w*sw+gap &&
      Math.abs(dx*b.ux+dz*b.uz)<b.w+a.w*cw+a.d*sw+gap &&
      Math.abs(dz*b.ux-dx*b.uz)<b.d+a.d*cw+a.w*sw+gap;
  }
  function townHouse(site, angle, kind, variant, baseDepth, d) {
    const origin = [...site];
    const sin = Math.sin(angle), cos = Math.cos(angle);
    const point = (x,y,z) => [origin[0]-sin*x+cos*z, origin[1]+y,
      origin[2]+cos*x+sin*z];
    const shack = kind === 'shack', forge = kind === 'forge';
    const hall = kind === 'hall';
    const w = hall ? 8.4 : shack ? 2.8 : forge ? 5.3 : 4.3;
    const overhang=kind==='shop' ? 2.3 : 0.8;
    const shift=(overhang-0.8)/2;
    const lot=footprint(site[0]+cos*shift,site[2]+sin*shift,-sin,cos,w+0.8,d+0.8+shift);
    if (rightsOfWay.some(road=>overlaps(lot,road)) || occupied.some(other=>overlaps(lot,other,0.3))) return false;
    occupied.push(lot);
    const h = hall ? 10.8 : shack ? 4.9+variant%2 : forge ? 9 : 8+2*(variant%2);
    lot.building = building = { id: 'town:' + site[0] + ':' + site[2], origin: site.map(worldCoordinate) };
    const peak = shack ? 1.1 : 3.6, ridge = shack ? -w*0.65 : 0;
    const plaster = shack ? [0x766452,0x87735b][variant%2] : kind==='patched' ? 0xab9678
      : forge ? 0x756e62 : [0xd4bd97,0xc5aa85][variant%2];
    const roof = hall ? 0xa485cb : shack ? [0x706d62,0x887459][variant%2]
      : [0x965640,0x596c70,0xa66a49][variant%3];
    const timber = 0x584538;
    function front(color,x0,y0,x1,y1,z) {
      quad(color, point(x0,y0,z), point(x1,y0,z), point(x1,y1,z), point(x0,y1,z));
    }
    function block(color,x0,y0,z0,x1,y1,z1) {
      for (const z of [z0,z1]) front(color,x0,y0,x1,y1,z);
      for (const x of [x0,x1]) quad(color,point(x,y0,z0),point(x,y0,z1),point(x,y1,z1),point(x,y1,z0));
      quad(color,point(x0,y1,z0),point(x1,y1,z0),point(x1,y1,z1),point(x0,y1,z1));
    }
    collision = 'terrain';
    const footing = baseDepth;
    block(0x8c8474,-w-0.66,-footing,-d-0.66,w+0.66,-0.06,d+0.66);
    collision=null;
    const courses = Math.min(5,Math.max(2,Math.ceil(footing/0.95)));
    for (let i=0;i<courses;i++) {
      const low = -footing*(1-i/courses), high = -footing*(1-(i+1)/courses);
      const lip = 0.68+(i%2)*0.09;
      for (const z of [-d-lip,d+lip]) {
        for (let j=0;j<5;j++) {
          const left = -w-lip + (2*w+2*lip)*j/5;
          front(stoneShades[(i*3+j+variant)%5],left,low,left+(2*w+2*lip)/5,high,z);
        }
      }
      for (const x of [-w-lip,w+lip]) quad(stoneShades[(i+variant)%5],
        point(x,low,-d-lip),point(x,low,d+lip),point(x,high,d+lip),point(x,high,-d-lip));
    }
    collision='terrain';
    quad(0x9c9482,point(-w-0.8,0,-d-0.8),point(w+0.8,0,-d-0.8),
      point(w+0.8,0,d+0.8),point(-w-0.8,0,d+0.8));
    if (hall) {
      block(plaster,-w,0,-d,w,h,-d+0.45);
      for (const side of [-1,1]) {
        const x = side<0 ? -w : w-0.45;
        block(plaster,x,0,-d,x+0.45,h,d);
        const jamb = side<0 ? -w : 3.2;
        block(plaster,jamb,0,d-0.45,side<0 ? -3.2 : w,h,d);
        block(timber,side*5-0.7,0,-2.8,side*5+0.7,1.45,2.5);
      }
      block(timber,-3.2,6.8,d-0.45,3.2,h,d);
      // A flush threshold joins the level assembly floor to the uphill approach.
      const far = d+3;
      const sill = 0;
      quad(0x9c9482,point(-3.2,0,d+0.8),point(3.2,0,d+0.8),
        point(3.2,sill,far),point(-3.2,sill,far));
    } else block(plaster,-w,0,-d,w,h,d);
    for (const z of [-d,d]) triangle(plaster,point(-w,h,z),point(w,h,z),point(ridge,h+peak,z));
    roofs.push({lot,site,w:w+0.5,d:d+0.55,color:roof,eave:site[1]+h-0.18,
      peak:site[1]+h+peak,ridge});
    if (forge) block(0x585451,-w+0.4,h-1,-2,-w+2.4,h+6,0);
    collision = null;
    const face = d+0.05;
    if (hall) {
      // Expedition pennants flank the entrance; a compass rose marks the gable.
      for (const x of [-5.7,5.7]) {
        front(0x356967,x-0.85,2.5,x+0.85,7.8,face);
        triangle(0x356967,point(x-0.85,2.5,face),point(x,1.65,face),point(x+0.85,2.5,face));
      }
      for (let i=0;i<8;i++) {
        const mark = (a,r) => point(Math.cos(a)*r,9+Math.sin(a)*r,face+0.03);
        triangle(0xe1c784,mark(0,0),mark(i*Math.PI/4,i%2 ? 0.68 : 1.65),
          mark((i+1)*Math.PI/4,i%2 ? 1.65 : 0.68));
      }
    } else front(timber,-1.1,0,1.1,4.15,face);
    for (const x of [-w+0.2,w-0.55]) front(timber,x,0,x+0.35,h,face);
    if (shack) {
      for (let y=1.4;y<h;y+=1.5) front(0x655543,1.3,y,w,y+0.23,face);
      front(0x474944,-2.25,2.1,-1.35,3.3,face);
    } else if (!hall) {
      front(timber,-w,4.9,w,5.25,face);
      for (const x of [-w*0.54,w*0.54]) {
        front(0x54493d,x-0.9,5.6,x+0.9,7.5,face);
        front(0xe4be7c,x-0.62,5.85,x+0.62,7.25,face+0.04);
      }
    }
    if (kind === 'patched') {
      for (let i=0;i<3;i++) front(i%2 ? 0x8f7760 : 0x77634e,1.2,1+i*0.53,w-0.35,1.45+i*0.53,face+0.05);
    }
    if (kind === 'shop') {
      collision = 'terrain';
      for (let i=0;i<6;i++) {
        const x=-w+i*w/3;
        quad(i%2 ? 0xe2d2aa : variant%2 ? 0x57827a : 0xb55e48,
          point(x,5.85,d),point(x+w/3,5.85,d),point(x+w/3,5.1,d+2.3),point(x,5.1,d+2.3));
      }
      block(timber,-w,0,d+0.2,-1.55,1.8,d+2);
      collision = null;
      for (let i=0;i<3;i++) block(i%2 ? 0xa6a255 : 0xba794e,-w+0.2+i*0.8,1.8,d+0.6,-w+0.85+i*0.8,2.4,d+1.6);
    }
    if (forge) {
      front(0x403e38,-w+0.6,0,-1.7,3.8,face);
      front(0xea9351,-w+1.05,0.45,-2.15,2.4,face+0.04);
      front(0x484944,1.4,1.7,w-0.6,4.7,face);
      front(0xc6c9ba,2.8,2.85,3.25,4.45,face+0.06);
      front(0xd4ae66,2.25,2.6,3.8,2.86,face+0.06);
      front(0xab8056,2.86,2.03,3.2,2.6,face+0.06);
    }
    building = null;
    return true;
  }

  function dwelling(column,row,seed) {
    const wear = districtWear(column,row);
    const sample = ((seed*73+19)%101)/101;
    if (sample<wear*wear*0.87) return 'shack';
    return sample<wear ? 'patched' : 'house';
  }
  function segmentBox(a,b,halfWidth) {
    const dx=b[0]-a[0], dz=b[2]-a[2], length=Math.hypot(dx,dz);
    return footprint((a[0]+b[0])/2,(a[2]+b[2])/2,dx/length,dz/length,length/2,halfWidth);
  }
  function shelf(row,column,t) {
    const a=rimPoint(row,column), b=rimPoint(row+1,column);
    return a.map((v,i)=>v+t*(b[i]-v));
  }
  const descent=[];
  for (let row=0;row<6;row++) {
    let a=rimPoint(row,trailSectors[row]);
    for (let step=1;step<=8;step++) {
      const t=step/8, b=shelf(row,trailSectors[row]+t*(trailSectors[row+1]-trailSectors[row]),t);
      descent.push(segmentBox(a,b,9));
      a=b;
    }
  }
  rightsOfWay.push(...descent);
  const streets=[], stairs=[], halfLane=2.05;
  function street(a,b,seed,column,depth) {
    const box=segmentBox(a,b,halfLane);
    if (descent.some(trail=>overlaps(box,trail,4))) return;
    const corners=[a,b].flatMap(p=>[-1,1].map(sign=>groundAt(p[0]-sign*box.uz*halfLane,p[2]+sign*box.ux*halfLane)));
    const height=Math.max(...corners,groundAt(box.x,box.z))+0.65;
    if (!Number.isFinite(height)) return;
    a=[a[0],height,a[2]]; b=[b[0],height,b[2]];
    const lane={a,b,box,seed,column,depth};
    streets.push(lane);
    box.surfaceY=height;
    rightsOfWay.push(box);
    return lane;
  }
  function stair(a,b,seed) {
    const box=segmentBox(a,b,halfLane);
    if (descent.some(trail=>overlaps(box,trail,1)) || Math.abs(a[1]-b[1])>box.w*1.65) return;
    stairs.push({a,b,box,seed});
    rightsOfWay.push({...box,w:box.w+1.5,surfaceY:Math.max(a[1],b[1])});
  }
  const blocks=[];
  for (let block=0;block<32;block++) {
    const levels=[];
    for (let row=0;row<5;row++) {
      const seed=block*97+row*13;
      const left=block*5+0.34+0.48*noise(seed), right=block*5+4.08+0.5*noise(seed+1);
      const t=0.27+0.38*noise(seed+2), skew=(noise(seed+3)-0.5)*0.36;
      const lane=street(shelf(row,left,t-skew),shelf(row,right,t+skew),seed,left,row);
      levels.push(lane);
      const previous=levels[row-1];
      if (lane && previous) {
        const end=(block+row)%2 ? 'a' : 'b';
        const a=previous[end], b=lane[end], across=end==='a' ? 'b' : 'a';
        const outer=previous[across], inner=lane[across];
        const mix=(p,q,t)=>p.map((v,i)=>v+(q[i]-v)*t);
        // A deeper block folds around a second frontage halfway down the slope.
        const middle=Math.hypot(a[0]-b[0],a[2]-b[2])>31
          ? street(mix(a,b,0.5),mix(outer,inner,0.47),seed+4000,left,row) : null;
        if (middle) {
          stair(a,middle.a,seed); stair(middle.b,lane[across],seed+1);
        } else stair(a,b,seed);
      }
    }
    blocks.push(levels);
  }
  // Connect adjacent switchbacks at different elevations, leaving no circular street.
  for (let block=0;block<blocks.length;block++) {
    for (let candidate=0;candidate<5;candidate++) {
      const row=(block*3+1+candidate)%5;
      const a=blocks[block][row], b=blocks[(block+1)%blocks.length][row];
      if (!a || !b) continue;
      const crossing=segmentBox(a.b,b.a,halfLane);
      crossing.w=Math.max(0.1,crossing.w-3);
      if (stairs.some(f=>overlaps(crossing,f.box)) ||
          streets.some(s=>s!==a && s!==b && overlaps(crossing,s.box))) continue;
      stair(a.b,b.a,block+200);
      break;
    }
  }
  // The market's main lane doglegs inland between the shopfronts.
  const market=[];
  let previous;
  for (let c=31.6;c<44;c+=2.35) {
    const offset=16+10*Math.sin((c-31.6)*0.9);
    const lane=street(rimTop(c,offset),rimTop(c+1.8,offset+3),Math.round(c*13),c,0);
    if (lane && previous) stair(previous.b,lane.a,Math.round(c));
    if (lane) market.push(lane);
    previous=lane;
  }
  // At the open end of each terrace a short flight meets the actual terrain.
  for (const {a,b,box,seed} of streets) {
    const side=seed%2 ? -1 : 1, p=side<0 ? a : b;
    const x=p[0]+side*box.ux*6.5, z=p[2]+side*box.uz*6.5;
    const y=groundAt(x,z);
    const foot=[x,y-0.12,z];
    const toe=footprint(x,z,box.ux,box.uz,2,halfLane);
    if (Number.isFinite(y) && !rightsOfWay.some(other=>overlaps(toe,other,0.25))) stair(p,foot,seed);
  }

  function buildLane({a,b,box,seed,column=0,depth=0}, stepped) {
    const point=(t,side,h)=>[a[0]+(b[0]-a[0])*t-side*box.uz*halfLane,h,
      a[2]+(b[2]-a[2])*t+side*box.ux*halfLane];
    const dh=b[1]-a[1];
    const count=stepped ? Math.max(1,Math.ceil(Math.abs(dh)/0.38)) : 1;
    // Horizontal stone treads use a continuous walking surface between nosings.
    for (let i=0;i<count;i++) {
      const t=i/count, u=(i+1)/count;
      const pad=Math.min(0.08,2.8/(box.w*2),(1-Math.abs(dh)/(box.w*1.85))*0.5);
      const height=k=>a[1]+dh*Math.min(1,Math.max(0,(k-pad)/(1-2*pad)));
      const h=height(t), next=height(u);
      if (stepped && walk) {
        const p=[point(t,-1,h),point(t,1,h),point(u,1,next),point(u,-1,next)].map(v=>v.map(worldCoordinate));
        walk.add('street',p[0],p[1],p[2]); walk.add('street',p[0],p[2],p[3]);
      }
      const corners=[point(t,-1,h),point(t,1,h),point(u,1,h),point(u,-1,h)];
      collision=stepped ? null : 'street';
      quad(0x80796b,...corners);
      collision=null;
      if (!stepped) pave(...corners,districtWear(column,depth),seed);
      else {
        quad(stoneShades[(i+seed)%5],...corners.map(p=>[p[0],p[1]+0.018,p[2]]));
        quad(0x736f65,corners[2],corners[3],point(u,-1,next),point(u,1,next));
      }
      for (const side of [-1,1]) {
        const p=point(t,side,h), q=point(u,side,h);
        const py=groundAt(p[0],p[2]), qy=groundAt(q[0],q[2]);
        if (Number.isFinite(py+qy)) quad(stoneShades[(seed+i)%5],p,q,
          [q[0],Math.min(h,qy)-0.35,q[2]],[p[0],Math.min(h,py)-0.35,p[2]]);
      }
    }
  }
  for (const lane of streets) buildLane(lane,false);
  for (const flight of stairs) buildLane(flight,true);

  function frontage(lane,side,along,kind,seed,extension=0) {
    const {box,a,b}=lane;
    const depth=kind==='hall' ? 5.8 : (kind==='shack' ? 2.5 : 3.9)+extension;
    const overhang=kind==='shop' ? 2.3 : 0.8;
    const offset=halfLane+depth+overhang+0.14;
    const nx=-side*box.uz, nz=side*box.ux;
    const x=box.x+along*box.ux+nx*offset, z=box.z+along*box.uz+nz*offset;
    const rear=groundAt(x+nx*(depth+1),z+nz*(depth+1));
    const ground=groundAt(x,z);
    if (!Number.isFinite(ground+rear)) return;
    const streetY=a[1]+(b[1]-a[1])*(along/(box.w*2)+0.5);
    const height=kind==='hall' ? streetY : Math.max(streetY,rear+0.15);
    return townHouse([x,height,z],Math.atan2(-nz,-nx),kind,seed,
      Math.max(1.2,height-Math.min(ground,rear,a[1]-1)+1.2),depth);
  }
  for (const [block,row] of [[2,1],[17,2],[26,4]]) {
    const lane=blocks[block][row];
    if (lane) [0,-5,5,-8,8].some(along=>frontage(lane,1,along,'hall',block));
  }
  if (market.length) frontage(market[1],-1,0,'forge',33);
  for (const lane of [...streets,...stairs]) {
    const {box,seed}=lane;
    const column=lane.column ?? ((Math.atan2(box.z/0.89,box.x)/turn*sectors+sectors)%sectors);
    const depth=lane.depth ?? 2;
    for (const side of [-1,1]) {
      let start=-box.w+noise(seed+side+3)*2;
      for (let n=0;start<box.w;n++) {
        const lotSeed=seed*37+n*11+side+4;
        const shop=noise(lotSeed)<(market.includes(lane) ? 0.53 : 0.13);
        const kind=shop ? 'shop' : dwelling(column,depth,lotSeed);
        const half=kind==='shack' ? 3.6 : 5.1;
        if (start+2*half>box.w+1) break;
        // Fill deep parcels to the rear before trying a shallower footprint.
        const placed=[4.8,2.2,0].some(extra=>frontage(lane,side,start+half,kind,lotSeed,extra));
        start+=placed ? 2*half+0.42+noise(lotSeed+1)*0.45 : 2.5;
      }
    }
  }
  // Fit rear houses into unoccupied parcels, with a level entrance court
  // and a short flight out to the hillside. Reserve the exit before placing neighbours.
  for (let row=0;row<5;row++) {
    const bands=Math.ceil(Math.abs(radiusAt(0,row)-radiusAt(0,row+1))/5);
    for (let band=0;band<bands;band++) {
      const t=(band+0.5)/bands;
      const trail=trailSectors[row]+t*(trailSectors[row+1]-trailSectors[row]);
      for (let n=0;n<320;n++) {
        const column=(n+0.5*(band%2))/2;
        if (Math.abs(column-trail)<2.3 || (row===0 && Math.abs(column-26)<2.3)) continue;
        const seed=20000+row*5000+band*320+n, p=shelf(row,column,t);
        const kind=dwelling(column,row,seed), depth=kind==='shack' ? 2.5 : 4;
        const angle=column*turn/sectors+(band%2 ? 0.08 : -0.08);
        const nx=Math.cos(angle), nz=Math.sin(angle), ux=-nz, uz=nx;
        const half=kind==='shack' ? 3.6 : 5.1;
        const lot=footprint(p[0],p[2],ux,uz,half,depth+0.8);
        if (occupied.some(other=>overlaps(lot,other,0.3)) || rightsOfWay.some(other=>overlaps(lot,other))) continue;
        const offset=depth+0.8+halfLane+0.03, cx=p[0]+nx*offset, cz=p[2]+nz*offset;
        const a=[cx-ux*half,0,cz-uz*half], b=[cx+ux*half,0,cz+uz*half];
        const box=segmentBox(a,b,halfLane);
        if (occupied.some(other=>overlaps(box,other)) || rightsOfWay.some(other=>overlaps(box,other))) continue;
        const y=Math.max(groundAt(a[0]+nx*halfLane,a[2]+nz*halfLane),
          groundAt(b[0]+nx*halfLane,b[2]+nz*halfLane))+0.35;
        const rear=groundAt(p[0]-nx*(depth+0.8),p[2]-nz*(depth+0.8));
        if (!Number.isFinite(y+rear)) continue;
        a[1]=b[1]=y;
        const dir=seed%2 ? 1 : -1, end=dir>0 ? b : a;
        const x=end[0]+ux*dir*4.4, z=end[2]+uz*dir*4.4;
        const foot=[x,groundAt(x,z)-0.06,z], flight=segmentBox(end,foot,halfLane);
        flight.w+=1.5;
        if (!Number.isFinite(foot[1]) || Math.abs(y-foot[1])>3 ||
            occupied.some(other=>overlaps(other,flight)) || rightsOfWay.some(other=>overlaps(other,flight))) continue;
        if (!townHouse([p[0],y,p[2]],angle,kind,seed,Math.max(1.2,y-rear+1),depth)) continue;
        box.surfaceY=y;
        flight.surfaceY=Math.max(y,foot[1]);
        rightsOfWay.push(box,flight);
        buildLane({a,b,box,seed,column,depth:row},false);
        buildLane({a:end,b:foot,box:flight,seed,column,depth:row},true);
      }
    }
  }
  // Back-to-back residential wings share the parent building's street access.
  // Fit the longest roof that clears the neighbouring eaves and public passages.
  const frontages=occupied.slice();
  const parcelCells=new Map();
  function parcelKeys(lot) {
    const ex=Math.abs(lot.ux)*lot.w+Math.abs(lot.uz)*lot.d+0.3;
    const ez=Math.abs(lot.uz)*lot.w+Math.abs(lot.ux)*lot.d+0.3;
    const keys=[];
    for (let x=Math.floor((lot.x-ex)/24);x<=Math.floor((lot.x+ex)/24);x++) {
      for (let z=Math.floor((lot.z-ez)/24);z<=Math.floor((lot.z+ez)/24);z++) keys.push(x+','+z);
    }
    return keys;
  }
  function indexParcel(lot) {
    for (const key of parcelKeys(lot)) {
      if (!parcelCells.has(key)) parcelCells.set(key,[]);
      parcelCells.get(key).push(lot);
    }
  }
  for (const lot of [...occupied,...rightsOfWay]) indexParcel(lot);
  function rearWing(parent,side,w,d,shift,seed) {
    const radial=side===0 || side===2;
    const nx=radial ? (side-1)*parent.uz : side*parent.ux;
    const nz=radial ? (1-side)*parent.ux : side*parent.uz;
    const ux=-nz, uz=nx, spacing=(radial ? parent.d : parent.w)+d+0.34;
    const x=parent.x+nx*spacing+ux*shift, z=parent.z+nz*spacing+uz*shift;
    const angle=Math.atan2(z/0.89,x), radius=Math.hypot(x,z/0.89), reach=Math.hypot(w,d);
    if (radius+reach>radiusAt(angle,0) || radius-reach<radiusAt(angle,5)) return;
    const lot=footprint(x,z,ux,uz,w,d);
    if (parcelKeys(lot).some(key=>parcelCells.get(key)?.some(other=>overlaps(lot,other,0.16)))) return;
    const vertex=(u,v,h)=>[x+ux*u+nx*v,h,z+uz*u+nz*v];
    const corners=[[-w,-d],[w,-d],[w,d],[-w,d]];
    const ground=corners.map(([u,v])=>{const p=vertex(u,v,0);return groundAt(p[0],p[2]);});
    if (!ground.every(Number.isFinite)) return;
    const floor=Math.max(...ground)+0.15, eave=floor+5.1+noise(seed)*2.8;
    occupied.push(lot);
    lot.building = building = { id: 'wing:' + x + ':' + z, origin: [x,floor,z].map(worldCoordinate) };
    indexParcel(lot);
    const wall=seed%3===0 ? 0xb19b7d : 0xc5aa85;
    const roof=[0x965640,0x596c70,0xa66a49,0x887459][seed%4];
    const base=corners.map(([u,v],i)=>vertex(u,v,ground[i]-0.7));
    const sill=corners.map(([u,v])=>vertex(u,v,floor));
    const top=corners.map(([u,v])=>vertex(u,v,eave));
    collision='terrain';
    for (let i=0;i<4;i++) {
      const j=(i+1)%4;
      quad(stoneShades[(seed+i)%5],base[i],base[j],sill[j],sill[i]);
      quad(wall,sill[i],sill[j],top[j],top[i]);
    }
    const ridge=eave+0.55*w;
    const gableA=vertex(0,-d,ridge), gableB=vertex(0,d,ridge);
    triangle(wall,top[0],top[1],gableA);
    triangle(wall,top[2],top[3],gableB);
    roofs.push({lot,site:[x,floor,z],w,d,color:roof,eave,peak:ridge,ridge:0});
    collision=null;
    for (const u of [-w*0.48,w*0.48]) quad(0x534b40,
      vertex(u-0.55,d+0.025,eave-2.5),vertex(u+0.55,d+0.025,eave-2.5),
      vertex(u+0.55,d+0.025,eave-1),vertex(u-0.55,d+0.025,eave-1));
    building = null;
    return lot;
  }
  let wings=frontages;
  for (let course=0;course<5;course++) {
    const next=[];
    for (const [i,parent] of wings.entries()) {
      for (const side of course===0 ? [0,-1,1] : [0,-1,1,2]) {
        const seed=i*13+course*731+side+3;
        const span=side===0 || side===2 ? parent.w : parent.d;
        for (const fraction of [0,-0.8,0.8]) {
          for (const [w,d] of [[Math.min(span,6.7),6.8],[Math.min(span,5.2),4.2],[3.2,2.7],[2.2,2]]) {
            const lot=rearWing(parent,side,w,d,fraction*span,seed);
            if (lot) { next.push(lot); break; }
          }
        }
      }
    }
    wings=next;
  }
  collision='terrain';
  for (const {corners,shade} of townSurface) {
    const x=(corners[0][0]+corners[2][0])/2, z=(corners[0][2]+corners[2][2])/2;
    const nearby=parcelCells.get(Math.floor(x/24)+','+Math.floor(z/24)) || [];
    const masonry=nearby.some(l=>overlaps(footprint(x,z,1,0,4,4),l));
    quad(masonry ? 0x827c6d : shade,...corners);
  }
  // Extend the upper eaves into leftover slivers while keeping headroom over the lanes.
  for (const {lot,site,w,d,color,eave,peak,ridge} of roofs) {
    building = lot.building;
    let left=-w,right=w,back=-d,front=d;
    const point=(u,v,h)=>[site[0]+lot.ux*u+lot.uz*v,h,site[2]+lot.uz*u-lot.ux*v];
    const bounds=(l,r,b,f)=>{
      const center=point((l+r)/2,(b+f)/2,0);
      return footprint(center[0],center[2],lot.ux,lot.uz,(r-l)/2,(f-b)/2);
    };
    for (const edge of [0,1,2,3]) {
      for (const extra of [2.1,1.2,0.65,0.3]) {
        const l=left-(edge===0 ? extra : 0), r=right+(edge===1 ? extra : 0);
        const b=back-(edge===2 ? extra : 0), f=front+(edge===3 ? extra : 0);
        const outline=bounds(l,r,b,f);
        if (parcelKeys(outline).some(key=>parcelCells.get(key)?.some(other=>other!==lot &&
            !(other.surfaceY+5.6<eave) && overlaps(outline,other,0.12)))) continue;
        left=l;right=r;back=b;front=f;
        break;
      }
    }
    // Keep the original pitch to the wall and flatten the extended timber overhang.
    for (const [wall,edge] of [[-w,left],[w,right]]) {
      quad(color,point(wall,back,eave),point(wall,front,eave),point(ridge,front,peak),point(ridge,back,peak));
      if (edge!==wall) quad(color,point(wall,back,eave),point(wall,front,eave),
        point(edge,front,eave-0.18*Math.abs(edge-wall)),point(edge,back,eave-0.18*Math.abs(edge-wall)));
    }
    indexParcel(bounds(left,right,back,front));
  }
  building = null;
  const riverBands = [grass[0], 0xa59873, 0xb8aa84, 0x998f70,
    0x696f5d, 0x88876b, rock[1], grass[1]];
  let bank = riverSection(0);
  for (let step = 1; step <= 32; step++) {
    const next = riverSection(step);
    collision = 'terrain';
    for (let band = 0; band < riverBands.length; band++) {
      quad(riverBands[band], bank[band], next[band], next[band + 1], bank[band + 1]);
    }
    collision = null;
    function waterline(section, index, fraction) {
      const level = section[3][1] - 0.12;
      const p = section[index].map((v, axis) => v + fraction * (section[index + 1][axis] - v));
      p[1] = level + (index === 4 ? 0.025 * Math.sin(p[0] * 1.8 + p[2]) : 0);
      return p;
    }
    const waterlineBands = [[3, 0.32], [4, 0], [4, 0.55], [5, 0], [5, 0.71]];
    for (let j = 1; j < waterlineBands.length; j++) {
      const left = waterlineBands[j - 1], right = waterlineBands[j];
      const rapid = bank[3][1] - next[3][1] > 0.24;
      const shade = rapid && j % 2 ? 0x98cbc0 : [0, 0x79b3a2, 0x408f88, 0x337f80, 0x66a99a][j];
      quad(shade, waterline(bank, ...left), waterline(next, ...left),
        waterline(next, ...right), waterline(bank, ...right));
    }
    if (step % 3 === 1) {
      const inWater = step % 6 === 1;
      const a = inWater ? waterline(bank, 4, 0) : bank[2];
      const radius = inWater ? 0.46 : 0.23;
      const base = (angle) => [a[0] + radius * Math.cos(angle), a[1] + 0.015,
        a[2] + radius * 0.76 * Math.sin(angle)];
      for (let face = 0; face < 5; face++) {
        triangle(rock[face % 2], base(face * turn / 5), base((face + 1) * turn / 5),
          [a[0] + 0.08, a[1] + radius * 0.85, a[2]]);
      }
      if (inWater) {
        const downstream = waterline(riverSection(step + 1), 4, 0);
        for (const side of [-1, 1]) {
          triangle(foam, [a[0] + radius * side, a[1] + 0.07, a[2]],
            [a[0] + radius * side * 0.62, a[1] + 0.07, a[2]],
            [downstream[0] + radius * side, downstream[1] + 0.07, downstream[2]]);
        }
      }
    }
    bank = next;
  }
  const lipAngle = 26 * turn / sectors;
  const lipEdge = (side) => [riverLip[0] - Math.sin(lipAngle) * side * 2.7,
    riverLip[1], riverLip[2] + Math.cos(lipAngle) * side * 2.7];
  quad(water, bank[3], lipEdge(-1), lipEdge(1), bank[6]);

  function tapered(color, a, b, widthA, widthB, capStart = false, capEnd = false) {
    const axis = b.map((value, i) => value - a[i]);
    const length = Math.hypot(...axis);
    const [x, y, z] = axis.map((value) => value / length);
    const side = Math.hypot(x, z) > 0.01 ? [-z, 0, x] : [1, 0, 0];
    const n = Math.hypot(...side);
    const u = side.map((value) => value / n);
    const v = [y * u[2] - z * u[1], z * u[0] - x * u[2], x * u[1] - y * u[0]];
    const ring = (p, r, i) => p.map((value, k) =>
      value + r * (u[k] * Math.cos(i * turn / 6) + v[k] * Math.sin(i * turn / 6)));
    for (let i = 0; i < 6; i++) {
      if (capStart) triangle(color, a, ring(a, widthA, i + 1), ring(a, widthA, i));
      if (capEnd) triangle(color, b, ring(b, widthB, i), ring(b, widthB, i + 1));
      quad(color, ring(a, widthA, i), ring(a, widthA, i + 1),
        ring(b, widthB, i + 1), ring(b, widthB, i));
    }
  }

  const forestFloor = [0x45553a, 0x596d40, 0x667a48];
  const canopy = [0x284633, 0x3f6736, 0x668344];
  const bark = [0x403a2e, 0x645443, 0x536247];

  function terracePoint(sector, fraction) {
    const width = 9 + 32 * Math.sin(Math.PI * (sector - 85) / 69) ** 1.4;
    const point = rimPoint(7, sector, -width * fraction);
    point[1] += 2.5 * fraction * Math.sin(sector * 0.31) - 4.5 * fraction;
    return point;
  }

  const forestTrailStart = rimPoint(7, trailSectors[7]);
  const [, forestX, , forestZ] = descentRoute[2];
  const trailX = forestX - forestTrailStart[0], trailZ = forestZ - forestTrailStart[2];
  const trailLength = Math.hypot(trailX, trailZ);
  collision = 'terrain';
  for (let sector = 85; sector < 154; sector++) {
    for (let strip = 0; strip < 4; strip++) {
      const inner = (strip + 1) / 4;
      const outer = strip / 4;
      const corners = [terracePoint(sector, outer), terracePoint(sector + 1, outer),
        terracePoint(sector + 1, inner), terracePoint(sector, inner)];
      quad(forestFloor[(sector * 3 + strip * 7) % 3], ...corners);
      if (Math.abs(sector - trailSectors[7]) <= 5) {
        paintTrail(corners.map(p => [p, ((p[0] - forestTrailStart[0]) * trailZ -
          (p[2] - forestTrailStart[2]) * trailX) / trailLength]), 3.4, 0x887f5d);
      }
    }
    const a = terracePoint(sector, 1);
    const b = terracePoint(sector + 1, 1);
    quad(rock[1], a, b, rimPoint(8, sector + 1), rimPoint(8, sector));
  }

  collision = null;
  function mistTree(base, height, index) {
    const sign = Math.sign(height);
    const trunkWidth = 2.1 + index % 4 * 0.42;
    const bend = Math.sin(index * 1.9) * 3.8;
    const middle = [base[0] + bend * 0.42, base[1] + height * 0.46, base[2] - bend * 0.2];
    const crown = [base[0] + bend, base[1] + height, base[2] + bend * 0.55];
    collision = 'wall';
    tapered(bark[0], base, middle, trunkWidth, trunkWidth * 0.66);
    tapered(bark[1], middle, crown, trunkWidth * 0.66, trunkWidth * 0.26);

    collision = null;
    for (let shelf = 0; shelf < 3; shelf++) {
      const angle = index * 1.4 + shelf * 1.9;
      const t = 0.23 + shelf * 0.15;
      const x = base[0] + bend * t + Math.cos(angle) * trunkWidth * 0.84;
      const z = base[2] + Math.sin(angle) * trunkWidth * 0.84;
      const y = base[1] + height * t;
      tapered(0x785044, [x, y - 0.25, z], [x, y, z], 0.7, 1.12 + shelf * 0.19);
      tapered(0xbda88a, [x, y, z], [x, y + 0.19, z], 1.12 + shelf * 0.19, 0.05);
    }

    for (let branch = 0; branch < 5; branch++) {
      const angle = index + branch * turn / 5;
      const x = Math.cos(angle);
      const z = Math.sin(angle);
      const reach = 4.9 + (index + branch) % 4 * 0.8;
      const root = [base[0] + x * reach, base[1] - sign * 0.6, base[2] + z * reach];
      const shoulder = [base[0] + x * 1.1, base[1] + sign * 4.5, base[2] + z * 1.1];
      triangle(bark[2], shoulder, root, [root[0] + z * 0.9, root[1], root[2] - x * 0.9]);
      triangle(bark[1], shoulder, [root[0] - z * 0.9, root[1], root[2] + x * 0.9], root);

      const limb = [crown[0] + x * reach, crown[1] - sign * (1 + branch % 3), crown[2] + z * reach];
      const fork = middle.map((value, axis) => value * 0.52 + crown[axis] * 0.48);
      collision = sign < 0 ? 'tree' : null;
      tapered(bark[0], fork, limb, 0.94, 0.17, sign < 0, sign < 0);
      // Both halves of a walkable crown share the same hexagonal rim at the limb.
      const skirtOffset = sign < 0 ? 0.6 * 1.3 / 2.2 : 0.6;
      const skirt = [limb[0] + x * skirtOffset, limb[1] - 1.3, limb[2] + z * skirtOffset];
      const top = [limb[0] - x * 0.6, limb[1] + 2.2, limb[2] - z * 0.6];
      tapered(canopy[0], skirt, limb, 2.1, reach, sign < 0);
      tapered(canopy[(branch + index) % 2 + 1], limb, top, reach, 1, false, sign < 0);
      collision = null;
      if (sign < 0 || branch % 2 === 0) {
        const hanging = [limb[0] + z * 1.1, limb[1] - 4.3 - (index + branch) % 5, limb[2] - x];
        tapered(roots, limb, hanging, 0.23, 0.045);
      }
    }
  }

  // Each radial band shares its inner edge with the previous band.
  const forestDepths = [0, 39, 92, 151, 216, 274];
  const ceilingColors = [0x68724f, 0x485741, 0x344338, 0x242f2c, 0x182221];
  const floorColors = [0x657048, 0x4b583d, 0x394633, 0x29352b, 0x1b2623];
  function forestRing(sector, band, lower) {
    const angle = sector * turn / sectors;
    const t = band / (forestDepths.length - 1);
    const point = rimPoint(9 + lower, sector, forestDepths[band] * (1 + 0.065 * Math.cos(angle * 5)));
    point[1] += Math.sin(t * Math.PI / 2) * (lower ? -13 : 49.5)
      + t * (2 * Math.cos(angle * 6 + band) + Math.sin(angle * 11));
    return point;
  }
  for (let band = 1; band < forestDepths.length; band++) {
    for (let i = 0; i < sectors; i++) {
      for (const lower of [0, 1]) {
        collision = lower ? 'terrain' : 'wall';
        if(lower && band===1 && i>=88 && i<92) continue;
        const shade=lower && (band===1 || (band===2 && (i*31)%19<7)) ? rock[2+i%2] :
          (lower ? floorColors : ceilingColors)[band-1];
        quad(shade,
          forestRing(i, band - 1, lower), forestRing(i + 1, band - 1, lower),
          forestRing(i + 1, band, lower), forestRing(i, band, lower));
      }
      collision = 'wall';
      if (band === forestDepths.length - 1) {
        quad(rock[4], forestRing(i, band, 0), forestRing(i + 1, band, 0),
          forestRing(i + 1, band, 1), forestRing(i, band, 1));
      }

    }
  }

  // Barycentric placement keeps roots on the same triangles used for walking.
  function forestSurface(sector, band, t, lower) {
    const i = Math.floor(sector), u = sector-i;
    const a = forestRing(i,band-1,lower), c = forestRing(i+1,band,lower);
    const b = u>t ? forestRing(i+1,band-1,lower) : forestRing(i,band,lower);
    return a.map((v,k)=>v*(1-Math.max(u,t))+b[k]*Math.abs(u-t)+c[k]*Math.min(u,t));
  }

  // The forest floor folds into a cut below its inner rim; the gallery exits
  // through the back of a real third-layer side chamber.
  const mouthSection=t=>[88,92].map(s=>forestSurface(s,1,t,1));
  let lip=mouthSection(0);
  for(let j=1;j<=8;j++) {
    const t=j/8, surface=mouthSection(t);
    const cut=surface.map(p=>[p[0],p[1]-13*t,p[2]]);
    collision='street';quad(rock[3],lip[0],lip[1],cut[1],cut[0]);
    for(let k=0;k<2;k++) {
      const prev=mouthSection((j-1)/8)[k];
      collision='wall';quad(rock[2],prev,surface[k],cut[k],lip[k]);
    }
    lip=cut;
  }
  const middle=pair=>pair[0].map((v,k)=>(v+pair[1][k])/2);
  const first=middle(lip),last=middle(faultExit.floor);
  const radius=p=>Math.hypot(p[0],p[2]/0.89);
  const bearing=p=>Math.atan2(p[2]/0.89,p[0]);
  const delta=Math.atan2(Math.sin(bearing(last)-bearing(first)),Math.cos(bearing(last)-bearing(first)));
  const tunnelCenter=t=>{
    const r=radius(first)*(1-t)+radius(last)*t+80*Math.sin(Math.PI*t);
    const theta=bearing(first)+delta*t;
    return [r*Math.cos(theta),first[1]+(last[1]-first[1])*t,r*Math.sin(theta)*0.89];
  };
  const distances=[0];
  for(let j=1;j<=64;j++) {
    const a=tunnelCenter((j-1)/64),b=tunnelCenter(j/64);
    distances.push(distances[j-1]+Math.hypot(a[0]-b[0],a[2]-b[2]));
  }
  let section=[...lip,...lip.map(p=>[p[0],p[1]+8,p[2]])];
  for(let j=1;j<=64;j++) {
    const t=j/64,c=tunnelCenter(t),before=tunnelCenter(t-0.001),after=tunnelCenter(t+0.001);
    c[1]=first[1]+(last[1]-first[1])*distances[j]/distances[64];
    const tx=after[0]-before[0],tz=after[2]-before[2],len=Math.hypot(tx,tz);
    const side=[-tz/len,0,tx/len];
    const frame=[-1,1,-1,1].map((sign,k)=>c.map((v,axis)=>v+sign*side[axis]*4+(axis===1&&k>1?8:0)));
    const target=t<0.5 ? [...lip,...lip.map(p=>[p[0],p[1]+8,p[2]])] : faultExit.frame;
    const center=t<0.5 ? first : last, blend=Math.min(1,t*8,(1-t)*8);
    // Order the two sides consistently as the passage turns back towards the cliff.
    const flip=(target[1][0]-target[0][0])*side[0]+(target[1][2]-target[0][2])*side[2]<0;
    if(flip && j===1) section=[section[1],section[0],section[3],section[2]];
    const next=frame.map((p,k)=>p.map((v,a)=>v*blend+(c[a]+target[flip?(k^1):k][a]-center[a])*(1-blend)));
    for(const [a,b] of [[0,1],[1,3],[3,2],[2,0]]) {
      collision=a===0 ? 'street' : 'wall';quad(a===0 ? rock[3] : rock[2],section[a],section[b],next[b],next[a]);
    }
    section=next;
  }
  collision=null;
  const ceiling=forestSurface(85,2,0.93,0);
  const innerCeiling=forestSurface(85,1,0,0);
  const ceilingRun=Math.hypot(ceiling[0]-innerCeiling[0],ceiling[2]-innerCeiling[2]);
  const dx=(ceiling[0]-innerCeiling[0])/ceilingRun,dz=(ceiling[2]-innerCeiling[2])/ceilingRun;
  const deckY=ceiling[1]-24;
  const local=(x,y,z)=>[ceiling[0]+x*dx-z*dz,y,ceiling[2]+x*dz+z*dx];
  const tower=(j,r,y)=>local(Math.cos((j+0.5)*turn/10)*r,y,Math.sin((j+0.5)*turn/10)*r);
  const iron=0x404744, masonry=0x454a4d, timber=0x69513c;
  tapered(bark[0],local(8,ceiling[1]+2,0),local(7,deckY-5,0),9,4,true,true);
  for(let j=0;j<10;j++) {
    const next=j+1;
    collision='street';
    triangle(timber,local(0,deckY,0),tower(j,12.8,deckY),tower(next,12.8,deckY));
    for(let level=0;level<3;level++) {
      const y=deckY+level*7,r=9+level*1.2;
      if(level || j!==4) {
        collision='wall';
        quad(j%3 ? masonry : 0x565b56,tower(j,r,y),tower(next,r,y),tower(next,r+1.2,y+7),tower(j,r+1.2,y+7));
        const a=tower(j,r+1.15,y+2),b=tower(next,r+1.15,y+2);
        const windowPoint=(t,h)=>a.map((v,k)=>v+t*(b[k]-v)+(k===1?h:0));
        collision=null;
        quad(0xe4b772,windowPoint(0.32,0),windowPoint(0.68,0),windowPoint(0.68,2),windowPoint(0.32,2));
        triangle(0xe4b772,windowPoint(0.32,2),windowPoint(0.68,2),windowPoint(0.5,3));
      }
      collision='floor';
      quad(timber,tower(j,r+1.2,y+7),tower(next,r+1.2,y+7),tower(next,r+3.4,y+7),tower(j,r+3.4,y+7));
      collision=null;
      tapered(wood,tower(j,r,y+3),tower(j,r+3.3,y+7),0.38,0.28);
      tapered(wood,tower(j,r+3.3,y+7),tower(j,r+3.3,y+9),0.18,0.18);
      tapered(wood,tower(j,r+3.3,y+9),tower(next,r+3.3,y+9),0.13,0.13);
    }
    collision='floor';
    triangle(masonry,local(0,deckY+21,0),tower(j,12.6,deckY+21),tower(next,12.6,deckY+21));
    collision=null;
    if(j%2===0) tapered(iron,tower(j,14,deckY+9),tower(j,20,ceiling[1]+2),0.38,0.48);
    tapered(bark[1],local(8,ceiling[1]-4,0),tower(j,24,ceiling[1]+2),2.1,0.9);
  }
  const bridge=(t,side,h=0)=>local(-24+14*t,deckY+h,side);
  for(let i=0;i<8;i++) {
    const t=i/8,u=(i+1)/8;
    collision='street';
    quad(i%3 ? 0x80644b : timber,bridge(t,-2.7),bridge(t,2.7),bridge(u,2.7),bridge(u,-2.7));
    collision=null;
    for(const side of [-2.7,2.7]) {
      if(i%4===0) tapered(iron,bridge(t,side),bridge(t,side,2.5),0.16,0.16);
      tapered(wood,bridge(t,side,2.5),bridge(u,side,2.5),0.10,0.10);
    }
  }
  collision=null;
  tapered(timber,local(-9,deckY,6),local(-9,deckY+8,6),0.65,0.52);
  tapered(iron,local(-9,deckY+8,6),local(-15,deckY+7,6),0.32,0.32);
  tapered(iron,local(-15,deckY+7,6),local(-15,deckY-2,6),0.08,0.08);
  const crownOffsets=[-65,-50,-31];
  for (const offset of crownOffsets) {
    const crownY=deckY;
    const rootY=ceiling[1]+(ceiling[1]-innerCeiling[1])*offset/ceilingRun+5;
    for (const side of [-1,1]) {
      collision='wall';
      tapered(bark[side===1 ? 0 : 1],local(offset,rootY,side*3),
        local(offset-1,crownY-2,side*8),1.85,0.35);
    }
    const crown=j=>local(offset+8*Math.cos(j*turn/8),crownY,9*Math.sin(j*turn/8));
    for (let j=0;j<8;j++) {
      collision='tree';
      triangle(canopy[j%3],local(offset,crownY,0),crown(j+1),crown(j));
      triangle(canopy[0],local(offset-1,crownY-3,0),crown(j),crown(j+1));
    }
  }
  collision=null;
  function nearCamp(p) {
    const x=(p[0]-ceiling[0])*dx+(p[2]-ceiling[2])*dz;
    const z=-(p[0]-ceiling[0])*dz+(p[2]-ceiling[2])*dx;
    return x>-82 && x<27 && Math.abs(z)<25;
  }

  function groveTree(base,height,spread,seed) {
    const [x,y,z] = base;
    const tip = [x+1.4*Math.sin(seed), y+height, z+1.4*Math.cos(seed)];
    collision='wall';
    tapered(bark[seed%2],base,tip,1.6+seed%3*0.3,0.8);
    for(let lobe=0;lobe<3;lobe++) {
      const angle=seed+lobe*turn/3;
      const cx=tip[0]+spread*0.44*Math.cos(angle), cz=tip[2]+spread*0.44*Math.sin(angle);
      const cy=tip[1]+1.1*Math.sin(seed+lobe);
      const radius=spread*(0.70+0.05*(seed%3));
      const ring=j=>[cx+radius*Math.cos(angle+j*turn/7),cy,cz+radius*Math.sin(angle+j*turn/7)];
      collision='tree';
      for(let j=0;j<7;j++) {
        const a=ring(j), b=ring(j+1);
        triangle(canopy[(seed+lobe)%3],[cx,cy+2.1,cz],b,a);
        triangle(canopy[(seed+lobe+1)%3],[cx,cy-2.8,cz],a,b);
      }
    }
    collision=null;
  }

  let seed=0;
  for(let band=1;band<forestDepths.length;band++) {
    const rows=Math.ceil((forestDepths[band]-forestDepths[band-1])/18);
    for(let r=0;r<rows;r++) {
      const t=(r+0.5)/rows;
      const radius=50+forestDepths[band-1]*(1-t)+forestDepths[band]*t;
      const trees=Math.ceil(turn*radius/18);
      for(let j=0;j<trees;j++) {
        seed++;
        const sector=(j+(r%2)*0.5+0.21*Math.sin(seed*2.4))*sectors/trees;
        const offset=t+0.17*Math.cos(seed*1.8)/rows;
        const upper=forestSurface(sector,band,offset,0),lower=forestSurface(sector,band,offset,1);
        const edge=(band-1+offset)/5;
        const clearing=Math.sin(sector*0.24+band*1.2)+0.7*Math.cos(sector*0.43-band);
        if (!nearCamp(upper) && (Math.hypot(upper[0]+46,upper[2]+9)<53 ||
            (clearing<0.12+edge*0.95 && noise(seed+41)<0.49+0.37*edge)))
          groveTree(upper,-11-seed%9,12+seed%4,seed);
        if ((band===1 && sector>=85 && sector<=95)) continue;
        if (noise(seed+532)<0.14+0.42*edge && !(band===1 && offset<0.65)) {
          groveTree(forestSurface(sector+0.35,band,offset,1),9+seed%7,7+seed%3,seed);
        }
        collision=null;
        if (band===1 || (band===2 && noise(seed)<0.45)) continue;
        for(let tuft=0;tuft<3;tuft++) {
          const root=forestSurface(sector+0.4*tuft,band,offset,1);
          if (tuft===0 && seed%3===0) {
            for(let frond=0;frond<5;frond++) {
              const angle=seed+frond*turn/5, dx=Math.cos(angle), dz=Math.sin(angle);
              const [x,y,z]=root;
              const tip=[x+3.5*dx,y+1.5,z+3.5*dz];
              for(let leaflet=1;leaflet<=4;leaflet++) {
                const t=leaflet/5;
                const stem=[x+3.5*t*dx,y+2.3*t,z+3.5*t*dz];
                for(const side of [-1,1]) {
                  const width=side*(1-t);
                  triangle(grass[1],stem,[stem[0]-width*dz,stem[1]+0.2,stem[2]+width*dx],tip);
                }
              }
            }
          }
          for(let blade=0;blade<6;blade++) {
            const angle=seed+blade*2.4, dx=Math.cos(angle), dz=Math.sin(angle);
            const [x,y,z]=root;
            triangle(grass[(seed+tuft)%3],[x-0.34*dz,y,z+0.34*dx],
              [x+0.34*dz,y,z-0.34*dx],[x+dx*(1+tuft),y+1.2+0.8*Math.cos(angle),z+dz*(1+tuft)]);
          }
        }
      }
    }
  }

  collision = null;
  for (let i = 0; i < 31; i++) {
    const sector = 89 + i * 17 % 61;
    if (Math.abs(sector - trailSectors[7]) < 2) continue;
    const base = terracePoint(sector, 0.17 + (i * 11 % 66) / 100);
    mistTree(base, 17 + i * 7 % 28, i);

    const fern = terracePoint(sector - 1.1, 0.22 + (i * 27 % 63) / 100);
    for (let leaf = 0; leaf < 6; leaf++) {
      const angle = i + leaf * turn / 6;
      const x = Math.cos(angle);
      const z = Math.sin(angle);
      const middle = [fern[0] + x * 1.2, fern[1] + 1.4, fern[2] + z * 1.2];
      const tip = [fern[0] + x * 2.5, fern[1] + 0.9, fern[2] + z * 2.5];
      quad(canopy[leaf % 3], fern, [middle[0] + z * 0.6, middle[1], middle[2] - x * 0.6],
        tip, [middle[0] - z * 0.6, middle[1], middle[2] + x * 0.6]);
    }
  }

  // Saplings from the forest spread uphill in patches along the lower meadows.
  for (let i=0;i<60;i++) {
    const row = i < 7 ? 4 : i < 24 ? 5 : 6;
    const sector = (i*47 + 15) % sectors;
    const t = 0.1 + ((i * 29) % 79) / 100;
    if (row===4 && t<0.88) continue;
    const pathSector = trailSectors[row] + t * (trailSectors[row+1]-trailSectors[row]);
    if (Math.abs(sector-pathSector) < 4) continue;
    const a = rimPoint(row,sector), b = rimPoint(row+1,sector);
    const step=Math.floor(t*24);
    const left=row>=5 ? bluffPoint(row,sector,step/24) : a;
    const right=row>=5 ? bluffPoint(row,sector,(step+1)/24) : b;
    const base=left.map((v,axis)=>v+(right[axis]-v)*(row>=5 ? t*24-step : t));
    mistTree(base, 4 + row + (i*7%10), i+150);
  }

  for (let i = 0; i < 17; i++) {
    const root = rimPoint(9,(i*29+12)%sectors,4.5);
    mistTree(root,-12-i*5%9,i+31);
  }

  for (const sector of [21, 34, 93, 120]) {
    const base = rimPoint(3, sector, 3);
    for (let stone = 0; stone < 4; stone++) {
      const bottom = [base[0] + Math.sin(stone * 1.2) * 0.34, base[1] + stone * 0.52, base[2]];
      const top = [bottom[0] + 0.12, bottom[1] + 0.52, bottom[2] + 0.09];
      tapered(stone % 2 ? 0x8c8275 : rock[0], bottom, top, 1.14 - stone * 0.2, 0.96 - stone * 0.2);
    }
  }

  for (let i = 0; i < 95; i++) {
    const column = (i * 19 + 3) % sectors;
    const row = i < 47 ? 0 : i < 72 ? 3 : 9;
    const base = rimPoint(row, column, row === 0 ? 3 + i % 12 : 2.2);
    if (row === 0 && column >= 22 && column <= 30) continue;
    const direction = row === 9 ? -1 : 1;
    const height = (3.1 + (i * 7 % 11) * 0.36) * direction;
    const crown = [base[0] + 0.6 * Math.sin(i), base[1] + height, base[2] + 0.45 * Math.cos(i)];
    tapered(wood, base, crown, 0.38, 0.16);
    for (let branch = 0; branch < 3; branch++) {
      const angle = branch * turn / 3 + i;
      const leaf = [crown[0] + Math.cos(angle) * 1.4, crown[1] + direction * 0.7,
        crown[2] + Math.sin(angle) * 1.4];
      tapered(wood, base.map((value, axis) => value * 0.35 + crown[axis] * 0.65), leaf, 0.16, 0.06);
      tapered(grass[(i + branch) % 3],
        [leaf[0], leaf[1] - 1.1, leaf[2]], leaf, 0.15, 1.25);
      tapered(grass[(i + branch + 1) % 3], leaf,
        [leaf[0] + 0.3, leaf[1] + 1.4, leaf[2] - 0.4], 1.25, 0.03);
    }
  }

  for (let i = 0; i < 59; i++) {
    const start = rimPoint(9, (i * 9 + 11) % sectors, 1);
    let point = start;
    for (let segment = 1; segment <= 4; segment++) {
      const t = segment / 4;
      const end = [
        start[0] * (1 - 0.12 * t) + Math.sin(i + segment * 0.7) * t,
        start[1] - (8 + i % 9) * t,
        start[2] * (1 - 0.09 * t) + 1.2 * Math.cos(i + t) * t,
      ];
      tapered(i % 3 ? roots : wood, point, end, (1.02 - t) * 0.48, (1 - t) * 0.36 + 0.03);
      point = end;
    }
  }

  for (const [column, width, end] of [[26, 2.7, 16], [92, 3.1, 19], [146, 1.5, 13], [42, 1.4, 16], [110, 1.1, 15]]) {
    // Follow successive wall terraces. Beyond an overhang falling water keeps its
    // horizontal position until the rock face catches up with the stream.
    const lanes = 7;
    for (let lane = 0; lane < lanes; lane++) {
      let previous;
      let lastRadius = Infinity;
      for (let step = 0; step <= end * 4; step++) {
        const row = Math.min(end - 1, Math.floor(step / 4));
        const t = step / 4 - row;
        const bend = Math.sin(step * 0.16) * 0.85 + Math.sin(step * 0.37) * 0.22;
        const sector = column + bend;
        const a = rimPoint(row, sector, -3.2);
        const b = rimPoint(row + 1, sector, -3.2);
        const p = a.map((v, axis) => v + t * (b[axis] - v));
        const r = Math.hypot(p[0], p[2]);
        const radius = Math.min(r, lastRadius + 0.04);
        const angle = Math.atan2(p[2], p[0]);
        const spread = width * (0.85 + 0.15 * Math.cos(step * 0.41));
        const lateral = (lane / (lanes - 1) * 2 - 1) * spread;
        const point = [radius * Math.cos(angle) - Math.sin(angle) * lateral,
          p[1], radius * Math.sin(angle) + Math.cos(angle) * lateral];
        const strand = spread / (lanes - 1) * (1.35 + 0.18 * Math.sin(step + lane));
        if (previous) tapered([0x5b9fa4, 0x99c9c6, 0x70afb0, 0xaed4cd][lane % 4],
          previous.point, point, previous.strand, strand);
        previous = { point, strand };
        lastRadius = radius;
      }
    }
  }

  const shelfRows = [21, 22, 23, 24, 24.65];
  const shelfSectors = shelfRows.map(() => new Set());
  function shelfHeight(row) {
    const i = Math.floor(row);
    return (profiles[i][0] + (row - i) * (profiles[i + 1][0] - profiles[i][0])) * depthScale;
  }
  function shelfPoint(row, sector, fraction, drop = 0) {
    const i = Math.floor(row);
    const a = rimPoint(i, sector), b = rimPoint(i + 1, sector);
    const radiusFactor = 1.035 - fraction * (0.39 + 0.035 * Math.cos(sector * turn * 5 / sectors));
    return [(a[0] + (b[0] - a[0]) * (row - i)) * radiusFactor, shelfHeight(row) - drop,
      (a[2] + (b[2] - a[2]) * (row - i)) * radiusFactor];
  }
  const bowls = [
    [-33, -272, -24, 13], [32, -295, -35, 17], [20, -322, 23, 20],
    [-34, -343, 14, 19], [-13, -370, -30, 16], [29, -395, -8, 15],
    [-22, -301, -21, 15], [27, -344, 15, 17], [-26, -366, 19, 13],
    [4, -400, -21, 10], [30, -331, -17, 9],
    [-56, -306, 25, 18], [59, -350, 30, 22], [-52, -371, -38, 16],
    [43, -312, 48, 17], [-7, -390, 60, 20], [53, -347, -42, 19],
  ].map(([x, depth, z, radius]) => {
    const y = depth * depthScale;
    const tier = shelfRows.findIndex(row => shelfHeight(row) <= y - 38);
    const row = shelfRows[tier];
    const sector = (Math.round(Math.atan2(z, x) * sectors / turn) + sectors) % sectors;
    for (let offset = -7; offset < 7; offset++) shelfSectors[tier].add((sector + offset + sectors) % sectors);
    const root = shelfPoint(row, sector, 0.70);
    return [root[0] * 0.87, y, root[2] * 0.87, radius * 1.35, root];
  });
  // Stagger narrow spurs vertically so their crowns overlap in plan view.
  const spurs = [
    [1, 4, 0.14], [3, 27, 0.30], [0, 48, 0.22], [2, 73, 0.10],
    [4, 95, 0.18], [1, 117, 0.30], [3, 139, 0.12],
  ];
  for (const [tier, sector, tipFraction] of spurs) {
    const row = shelfRows[tier];
    for (let i = -4; i < 4; i++) shelfSectors[tier].add((sector + i + sectors) % sectors);
    function spurPoint(step, side, underside = false) {
      const t = step / 8;
      const bearing = sector + 4 * Math.sin(t * Math.PI + tier) * t + side * (3.4 - 1.6 * t);
      const bank = shelfPoint(row, bearing, 0.87);
      const reach = 1 - (1 - tipFraction) * t;
      return [bank[0] * reach, bank[1] + 3 * t - (underside ? 11 - 4 * t : 0), bank[2] * reach];
    }
    for (let step = 1; step <= 8; step++) {
      const ring = n => [spurPoint(n, -1), spurPoint(n, 1),
        spurPoint(n, 1, true), spurPoint(n, -1, true)];
      const a = ring(step - 1), b = ring(step);
      for (let face = 0; face < 4; face++) {
        const next = (face + 1) % 4;
        collision = face === 0 ? 'floor' : 'wall';
        quad(basinRock[face === 0 ? 1 : 0], a[face], b[face], b[next], a[next]);
      }
      collision = 'wall';
      if (walk && tier === 0 && step === 1) {
        walk.spawn = b[0].map((v, i) => worldCoordinate((v + b[1][i]) / 2, i));
      }
      if (step === 8) quad(basinRock[0], ...b);
      if (step % 2) continue;
      const root = b[0].map((v, axis) => (v + b[1][axis]) / 2);
      const angle = sector * turn / sectors;
      const lean = 13 * Math.sin(step + tier);
      bowls.push([root[0] * 0.93 - Math.sin(angle) * lean,
        root[1] + 32 + ((sector + step * 13) % 69),
        root[2] * 0.93 + Math.cos(angle) * lean, (15 + (sector + step) % 7) * 1.35, root]);
    }
  }
  for (const [tier, occupied] of shelfSectors.entries()) {
    const row = shelfRows[tier];
    for (const sector of occupied) {
      if (row>=24 && sector%80>=20 && sector%80<=42) continue;
      const section = i => [shelfPoint(row, i, 0), shelfPoint(row, i, 1),
        shelfPoint(row, i, 0.93, 12), shelfPoint(row, i, -0.15, 23)];
      const a = section(sector), b = section(sector + 1);
      for (let side = 0; side < 3; side++) {
        collision = side === 0 ? 'floor' : 'wall';
        quad(side === 0 ? basinRock[1] : basinRock[0], a[side], b[side], b[side + 1], a[side + 1]);
      }
      if (!occupied.has((sector + sectors - 1) % sectors)) quad(basinRock[0], ...a);
      if (!occupied.has((sector + 1) % sectors)) quad(basinRock[0], ...b);
    }
  }

  const links = new Map([[0, 6], [2, 7], [3, 8], [4, 9], [1, 10]]);
  for (const [index, [x, y, z, radius, root]] of bowls.entries()) {
    const knee = [(root[0] + x) / 2 + 4 * Math.sin(index), (root[1] + y) / 2, (root[2] + z) / 2];
    collision = 'wall';
    const stemRadius = radius * 3;
    tapered(basinLeaves[0], root, knee, stemRadius * 0.31, stemRadius * 0.23);
    tapered(basinLeaves[1], knee, [x, y - 6.8, z], stemRadius * 0.23, stemRadius * 0.16);

    const leafRadius = radius * 4;
    const segments = 32;
    const catchBowl = bowls[links.get(index)];
    const spillAngle = catchBowl ? Math.atan2(catchBowl[2] - z, catchBowl[0] - x) : index * 5 * turn / segments;
    const spillSector = (Math.round(spillAngle * segments / turn) + segments) % segments;
    function edge(i, distance, height) {
      const a = i * turn / segments;
      const wave = 1 + 0.09 * Math.sin(a * 5 + index) + 0.04 * Math.cos(a * 9);
      return [x + Math.cos(a) * leafRadius * distance * wave, y + height, z + Math.sin(a) * leafRadius * distance * wave];
    }

    for (let i = 0; i < segments; i++) {
      const lip = (sector) => edge(sector, 1, sector % segments === spillSector ? 0 : 0.7);
      const a = lip(i);
      const b = lip(i + 1);
      collision = 'floor';
      quad(basinLeaves[i % 5 ? 0 : 1], a, b, edge(i + 1, 0.07, -7), edge(i, 0.07, -7));
      triangle(basinLeaves[0], [x, y - 6.8, z], edge(i, 0.07, -7), edge(i + 1, 0.07, -7));
      collision = null;
      const vein = edge(i, 0.55, -4.4);
      triangle(0x859465, [x, y - 7.4, z], vein, edge(i + 0.35, 0.55, -4.45));
      triangle(0x859465, vein, a, edge(i + 0.35, 0.55, -4.45));
      quad(basinLeaves[2], a, edge(i, 0.86, -1.3), edge(i + 1, 0.86, -1.3), b);
      triangle(basinWater[i % 7 < 2 ? 1 : 0], [x, y - 0.12, z],
        edge(i, 0.94, -0.12), edge(i + 1, 0.94, -0.12));
    }

    const a = edge(spillSector - 0.5, 1, -0.12);
    const b = edge(spillSector + 0.5, 1, -0.12);
    const nextDepth = catchBowl ? catchBowl[1] - 0.11 : y - 26;
    const lip = a.map((v, axis) => (v + b[axis]) / 2);
    const fallAngle = spillSector * turn / segments;
    const spillX = catchBowl?.[0] ?? lip[0] + Math.cos(fallAngle) * 3;
    const spillZ = catchBowl?.[2] ?? lip[2] + Math.sin(fallAngle) * 3;
    for (let strand = -1; strand <= 1; strand++) {
      let previous = lip;
      for (let k = 1; k <= 12; k++) {
        const t = k / 12;
        const next = [lip[0] + (spillX - lip[0]) * t + strand * (b[0] - a[0]) * 0.19,
          lip[1] + (nextDepth - lip[1]) * t * t,
          lip[2] + (spillZ - lip[2]) * t + strand * (b[2] - a[2]) * 0.19];
        tapered(strand === 0 ? water : 0x70afb0, previous, next, 0.29, 0.27);
        previous = next;
      }
    }
  }

  for (let i = 0; i < sectors; i++) {
    const seabed = (sector) => {
      const p = rimPoint(30, sector);
      return [p[0], lakeHeight - 7, p[2]];
    };
    triangle(basinRock[1], [0, lakeHeight - 7, 0], seabed(i), seabed(i + 1));
    const inner = 78 * widthScale * 1.8;
    const outer = 101 * widthScale * 1.8;
    
    const c = lakePoint(i, outer, lakeHeight);
    const d = lakePoint(i + 1, outer, lakeHeight);
    const seaPoint = (sector, band) => {
      const p = lakePoint(sector, inner, lakeHeight);
      const t = band / 18;
      const x = p[0] * t, z = p[2] * t;
      return [x, lakeHeight + 0.28 * Math.sin(z * 0.22 + x * 0.04)
        + 0.1 * Math.sin(x * 0.31 - z * 0.18), z];
    };
    for (let band = 1; band <= 18; band++) {
      const p = seaPoint(i, band), q = seaPoint(i + 1, band);
      const shade = p[1] - lakeHeight > 0.21 ? lakeWater[1] : lakeWater[0];
      if (band === 1) triangle(shade, [0, lakeHeight, 0], p, q);
      else quad(shade, seaPoint(i, band - 1), p, q, seaPoint(i + 1, band - 1));
    }
    const shoalA = lakePoint(i,outer-15,lakeHeight+0.06);
    const shoalB = lakePoint(i+1,outer-15,lakeHeight+0.06);
    quad(lakeWater[1],seaPoint(i,18),shoalA,shoalB,seaPoint(i+1,18));
    quad(lakeWater[2],shoalA,c,d,shoalB);
    // Broken swell crests catch light across open water, with shorter breakers near shore.
    for (let band=0;band<4;band++) {
      if ((i*7+band*13)%11>1) continue;
      const radius=61+band*53+8*Math.sin(i*0.37+band);
      const span=0.5+0.8*Math.sin(i+band)**2;
      const crest=(t,offset)=>lakePoint(i+t*span,radius+offset+1.2*Math.sin(t*Math.PI),lakeHeight+0.43);
      triangle(waveCrest,crest(-1,0),crest(0,-0.6),crest(0,0.6));
      triangle(waveCrest,crest(0,0.6),crest(0,-0.6),crest(1,0));
    }
    collision = 'terrain';
    quad(lakeRock[2],c,d,terraceVertex(terraceCount-1,i+1,5),terraceVertex(terraceCount-1,i,5));
    collision = null;
  }

  // One broken reef connects the tidal shelf to the eastern dock.
  for(const [k,[x,h,z]] of reefLandings.slice(1,-1).entries()) {
    const edge=(i,scale,y)=>{
      const a=i*turn/12;
      const r=(5.7+0.8*Math.sin(3*a+k)+0.65*Math.cos(5*a-k))*scale;
      const along=r*(1.12+0.28*Math.sin(k))*Math.cos(a);
      const across=r*(0.85+0.12*Math.cos(k))*Math.sin(a);
      const bearing=k*1.37;
      return [x+along*Math.cos(bearing)-across*Math.sin(bearing),y,
        z+along*Math.sin(bearing)+across*Math.cos(bearing)];
    };
    collision='terrain';
    for(let i=0;i<12;i++) {
      quad(lakeRock[0],edge(i,1.45,lakeHeight-3),edge(i+1,1.45,lakeHeight-3),edge(i+1,1,h),edge(i,1,h));
      triangle(k%4===0?0xa8b9af:lakeRock[2],[x,h,z],edge(i,1,h),edge(i+1,1,h));
    }
    collision=null;
  }


  // Concentric masonry terraces sit low in the sea around a raised central drum.
  const citadel = [[30, -2], [29, 3], [25, 3], [24, 6], [20, 6], [19, 10],
    [14, 10], [14, 14], [11.5, 14.3], [10.4, 17], [7.2, 19.5], [2, 21]];
  function bastion(radius, height, i) {
    const a = i * turn / 48;
    return [radius * Math.cos(a), lakeHeight + height, radius * Math.sin(a)];
  }
  for (let i = 0; i < 48; i++) {
    collision = 'terrain';
    for (let j = 1; j < citadel.length; j++) {
      const [r, y] = citadel[j - 1], [s, h] = citadel[j];
      const color = r - s > 2 ? 0x49535a : i % 8 === 0 ? 0x353f45 : 0x262f37;
      quad(color, bastion(r, y, i), bastion(r, y, i + 1),
        bastion(s, h, i + 1), bastion(s, h, i));
    }
    triangle(0x424b52, bastion(2, 21, i), bastion(2, 21, i + 1), [0, lakeHeight + 21, 0]);
    collision = null;
    if (i % 3 !== 0) {
      quad(0xe0ac65, bastion(14.08, 11, i + 0.2), bastion(14.08, 11, i + 0.8),
        bastion(14.08, 12, i + 0.8), bastion(14.08, 12, i + 0.2));
    }
    if (i % 6 === 0) {
      tapered(0x485156, bastion(23, 5, i), bastion(18, 15, i), 1.7, 1.2);
      tapered(0x212832, bastion(18, 15, i), bastion(17.8, 16.3, i), 1.65, 1.65);
    }
  }
  for (const angle of [0.9, 3.5]) {
    const dock = (d, w, h) => [d * Math.cos(angle) - w * Math.sin(angle),
      lakeHeight + h, d * Math.sin(angle) + w * Math.cos(angle)];
    collision = 'terrain';
    quad(0x586064, dock(26, -2, 2.5), dock(44, -2, 2.5), dock(44, 2, 2.5), dock(26, 2, 2.5));
    collision = null;
    for (const d of [30, 36, 43]) for (const w of [-1.6, 1.6]) {
      tapered(0x353d40, dock(d, w, -1), dock(d, w, 3), 0.46, 0.38);
    }
  }

  for (let i = 0; i < 37; i++) {
    const angle = (i * 37 % sectors) * turn / sectors;
    const radius = (79 + (i * 13 % 18)) * widthScale;
    const x = Math.cos(angle) * radius;
    const z = Math.sin(angle) * radius * 0.87;
    for (let j = 0; j < 3; j++) {
      const tilt = (j - 1) * 3.2;
      const base = [x + tilt, lakeHeight - 0.4, z - tilt * 0.5];
      const shoulder = [x + tilt * 1.55, lakeHeight + 3.2 + ((i + j) % 7), z + tilt * 0.54];
      const tip = [shoulder[0] + tilt * 0.45, shoulder[1] + 2.8, shoulder[2] + 0.9];
      const width = 0.9 + (i + j) % 4 * 0.28;
      tapered(crystal[(i + j) % 3], base, shoulder, width * 0.72, width);
      tapered(crystal[(i + j + 1) % 3], shoulder, tip, width, 0.02);
    }
  }

  collision = 'terrain';
  for (const [index, [x, z, radius, height]] of [
    [-49, -39, 11, 6], [-26, -28, 8, 4], [38, -61, 14, 7],
    [51, -49, 7, 3], [18, 51, 16, 8], [-68, 53, 9, 5],
  ].entries()) {
    const islandPoint = (sector, scale, y) => {
      const angle = sector * turn / 14;
      const r = radius * scale * (1 + Math.sin(angle * 5 + index) * 0.16);
      return [x + Math.cos(angle) * r, lakeHeight + y, z + Math.sin(angle) * r * 0.76];
    };
    for (let i = 0; i < 14; i++) {
      quad(lakeRock[(i + index) % 2], islandPoint(i, 1, -0.5), islandPoint(i + 1, 1, -0.5),
        islandPoint(i + 1, 0.63, height), islandPoint(i, 0.63, height));
      triangle(lakeRock[2], [x + 0.6, lakeHeight + height + 0.8, z],
        islandPoint(i, 0.63, height), islandPoint(i + 1, 0.63, height));
    }
  }

  for (const [x, z, radius, height, lean] of [
    [-71, -34, 13, 35, -5], [-58, -54, 10, 26, 4], [-80, -55, 7, 19, -2],
    [61, -72, 11, 28, 5], [78, -60, 8, 39, -5], [100, -55, 6, 16, 3],
  ]) {
    const ledges = [[0, 1], [0.12, 0.8], [0.38, 0.92], [0.72, 0.56], [1, 0.32]];
    function spirePoint(step, i) {
      const [rise, scale] = ledges[step];
      const angle = i * turn / 13;
      const r = radius * scale * (1 + 0.16 * Math.sin(angle * 4 + x));
      return [x + lean * rise + Math.cos(angle) * r, lakeHeight + height * rise,
        z + Math.sin(angle) * r * 0.77];
    }
    for (let i = 0; i < 13; i++) {
      for (let j = 0; j < ledges.length - 1; j++) {
        quad(lakeRock[(i + j) % 3], spirePoint(j, i), spirePoint(j, i + 1),
          spirePoint(j + 1, i + 1), spirePoint(j + 1, i));
      }
      triangle(lakeRock[2], [x + lean, lakeHeight + height + 1.2, z],
        spirePoint(4, i), spirePoint(4, i + 1));
    }
  }

  for (const station of descentRoute) {
    const [layer,x,y,z] = station;
    const feet = [x,y,z].map(worldCoordinate);
    walk?.anchors.push({ layer, feet });
    if (station === lakeShoreStation) continue;
    const deck = (i,h) => [x+3.5*Math.cos(i*turn/8), y+h, z+3.5*Math.sin(i*turn/8)];
    for (let i=0;i<8;i++) {
      collision = layer==='shelf' ? 'street' : 'floor';
      triangle(0x907558,[x,y,z],deck(i,0),deck(i+1,0));
      collision = layer === 'rim' ? null : 'wall';
      quad(0x4e453b,deck(i,0),deck(i+1,0),deck(i+1,-0.65),deck(i,-0.65));
    }
    collision=null;
    if (layer === 'shelf') {
      const sector = Math.atan2(z / 0.89,x) * sectors / turn;
      collision = 'floor';
      quad(wood, deck(3,0), deck(5,0), rimPoint(10,sector+0.28,0.4), rimPoint(10,sector-0.28,0.4));
      collision = null;
    }
    const row = profiles.findIndex(([height]) => height * depthScale < y);
    if (row > 0 && y > lakeHeight + 30) {
      const sector = Math.atan2(z / 0.89,x) * sectors / turn;
      for (const side of [-1,1]) {
        tapered(wood,deck(side,0),rimPoint(row-1,sector+side*2,0.4),0.10,0.10);
      }
    }
  }
  return [...surfaces.entries()].map(([color, positions]) => ({
    color,
    positions: Float32Array.from(positions, (value, index) => worldCoordinate(value, index % 3)),
  }));
}
