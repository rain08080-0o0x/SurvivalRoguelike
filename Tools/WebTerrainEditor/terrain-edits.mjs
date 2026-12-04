export const layers = [
  { region: 'upper-layers', folder: 'UpperLayers', label: '第1層', low: -255, high: 500, focus: [0, 0, 0] },
  { region: 'upper-layers', folder: 'UpperLayers', label: '第2層', low: -850, high: -190, focus: [-130, -376, -176] },
  { region: 'layer-3', folder: 'Layer3', label: '第3層', low: -3350, high: -850, focus: [90, -1173, 250] },
  { region: 'layer-4', folder: 'Layer4', label: '第4層', low: -5540, high: -3200, focus: [210, -3491, -245] },
  { region: 'layer-5', folder: 'Layer5', label: '第5層', low: -6200, high: -5350, focus: [0, -5528, 0] },
];

export const emptyProject = () => ({ version: 1, brushes: [], roads: [], buildings: [], checkpoints: [], objects: [] });
const point = p => Array.isArray(p) && p.length === 3 && p.every(v => Number.isFinite(v) && Math.abs(v) <= 10000);

export function validateProject(project) {
  if (project?.version !== 1) throw new Error('編集データの形式が違います。');
  for (const key of ['brushes', 'roads', 'buildings', 'checkpoints']) {
    if (!Array.isArray(project[key]) || project[key].length > 300)
      throw new Error(`編集項目の形式または件数が範囲外です (${key})。`);
  }
  for (const b of project.brushes) {
    if (!point(b.center) || !Number.isFinite(b.radius) || b.radius < 2 || b.radius > 400 ||
        !Number.isFinite(b.amount) || Math.abs(b.amount) > 150 || !['raise', 'flatten'].includes(b.mode))
      throw new Error('地形ブラシの値が範囲外です。');
  }
  for (const road of project.roads) {
    if (!Number.isFinite(road.width) || road.width < 5 || road.width > 120 ||
        !Array.isArray(road.points) || road.points.length < 2 || road.points.length > 100 || !road.points.every(point))
      throw new Error('道路には有効な幅と2点以上の経由点が必要です。');
    for (let i = 1; i < road.points.length; i++) {
      const a = road.points[i - 1], b = road.points[i], span = Math.hypot(a[0] - b[0], a[2] - b[2]);
      if (span < 2 || Math.abs(a[1] - b[1]) > span * 0.45)
        throw new Error('道路の点が近すぎるか、勾配が45%を超えています。経由点を調整してください。');
    }
  }
  for (const b of project.buildings) {
    if (typeof b.id !== 'string' || !['move', 'copy', 'remove'].includes(b.op) ||
        (b.op === 'copy' && (typeof b.instance !== 'string' || !/^copy:[a-zA-Z0-9-]+$/.test(b.instance))) ||
        (b.op !== 'remove' && (!point(b.position) || !Number.isFinite(b.angle))))
      throw new Error('建物配置が不正です。');
  }
  for (const c of project.checkpoints)
    if (!Number.isInteger(c.index) || c.index < 0 || c.index > 100 || !point(c.position))
      throw new Error('中継地点の値が不正です。');
  const objects=project.objects??[];
  if(!Array.isArray(objects)||objects.length>300)throw Error('配置オブジェクトは300件までです。');
  const ids=new Set();
  for(const object of objects){
    if(!object || typeof object.id!=='string'||!/^object:[a-zA-Z0-9-]{1,80}$/.test(object.id)||
      ids.has(object.id)||!objectAssets.has(object.asset)||!Number.isInteger(object.layer)||
      !layers[object.layer]||!point(object.position)||!Number.isInteger(object.turn)||object.turn<0||object.turn>3)
      throw Error('配置オブジェクトに不正な値があります。');
    if (objectAssets.get(object.asset).kind === 'facility' &&
        (object.layer !== 0 || object.position[1] < -230))
      throw Error('店舗の入口は第1層上部の地上に配置してください。');
    const {low,high}=layers[object.layer];
    if(object.position[1]<low||object.position[1]>high)throw Error('配置先が選択中の層の高さから外れています。');
    ids.add(object.id);
  }
  return project;
}

function sculpt(p, brushes) {
  let y = p[1];
  for (const b of brushes) {
    const distance = Math.hypot(p[0] - b.center[0], y - b.center[1], p[2] - b.center[2]);
    if (distance >= b.radius) continue;
    const t = 1 - distance / b.radius;
    const weight = t * t * (3 - 2 * t);
    y += (b.mode === 'flatten' ? (b.center[1] - y) : b.amount) * weight;
  }
  return [p[0], y, p[2]];
}

export function captureTerrain(generate) {
  const triangles = [], buildings = new Map(), extraCollision = [];
  const walk = {
    anchors: [],
    add(kind, ...points) { extraCollision.push({ kind, points }); },
    capture(color, points, kind, building) {
      if (building) buildings.set(building.id, building.origin);
      triangles.push({ color, points, kind, id: building?.id });
    },
  };
  generate(walk, []);
  if (!triangles.length || !buildings.size) throw new Error('編集用の出力に対応した abyss-terrain.js が必要です。');
  return { triangles, buildings, anchors: walk.anchors, extraCollision };
}

export function visitEditedTerrain(base, project, visit, visitCollision = () => {}) {
  const overrides = new Map(), copies = new Map();
  for (const edit of project.buildings) {
    if (edit.op === 'copy') {
      if (!base.buildings.has(edit.id) || copies.has(edit.instance))
        throw new Error(`建物の複製元または識別子が不正です (${edit.id})。`);
      copies.set(edit.instance,edit);
    } else {
      if (!base.buildings.has(edit.id) && !copies.has(edit.id))
        throw new Error(`建物IDが元データにありません (${edit.id})。`);
      overrides.set(edit.id, edit);
    }
  }
  const copiesBySource = new Map();
  for (const copy of copies.values()) {
    if (!copiesBySource.has(copy.id)) copiesBySource.set(copy.id,[]);
    copiesBySource.get(copy.id).push(copy);
  }
  function place(triangle, edit, id) {
    if (edit?.op === 'remove') return;
    const origin = base.buildings.get(triangle.id);
    const target = edit?.position ?? sculpt(origin, project.brushes);
    const angle = (edit?.angle ?? 0) * Math.PI / 180, c = Math.cos(angle), s = Math.sin(angle);
    const points = triangle.points.map(([x,y,z]) => {
      x -= origin[0]; z -= origin[2];
      return [target[0] + c*x - s*z, target[1] + y - origin[1], target[2] + s*x + c*z];
    });
    visit(triangle.color, points, triangle.kind, id);
  }
  for (const triangle of base.triangles) {
    if (triangle.id) {
      place(triangle, overrides.get(triangle.id), triangle.id);
      for (const copy of copiesBySource.get(triangle.id) ?? [])
        place(triangle, overrides.get(copy.instance) ?? copy, copy.instance);
    } else {
      visit(triangle.color, triangle.points.map(p => sculpt(p, project.brushes)), triangle.kind);
    }
  }
  for (const {kind, points} of base.extraCollision)
    visitCollision(kind, points.map(p => sculpt(p, project.brushes)));
  for (const road of project.roads) {
    const edges = road.points.map((p, i, all) => {
      const a = all[Math.max(0, i - 1)], b = all[Math.min(all.length - 1, i + 1)];
      let x = b[0] - a[0], z = b[2] - a[2];
      if (!Math.hypot(x, z)) { x = p[0] - a[0]; z = p[2] - a[2]; }
      const scale = road.width / (2 * Math.hypot(x, z));
      return [[p[0]-z*scale,p[1]+0.6,p[2]+x*scale],[p[0]+z*scale,p[1]+0.6,p[2]-x*scale]];
    });
    for (let i = 1; i < edges.length; i++) {
      const [a,b] = edges[i-1], [c,d] = edges[i];
      visit(0x9b8568, [a,c,b], 'street');
      visit(0x9b8568, [b,c,d], 'street');
    }
  }
  const changes = new Map(project.checkpoints.map(c => [c.index, c.position]));
  return base.anchors.map((a, index) => ({ layer: a.layer, feet: changes.get(index) ?? sculpt(a.feet, project.brushes) }));
}
import { objectAssets } from './object-catalog.mjs';
