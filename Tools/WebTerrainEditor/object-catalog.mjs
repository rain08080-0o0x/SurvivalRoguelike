export const objectCatalog = [
  { id:'territory', kind:'enemy', label:'縄張り型の敵', color:'#ffab9b' },
  { id:'charger', kind:'enemy', label:'突進型の敵', color:'#ffab9b' },
  { id:'relic_ore', kind:'mining', label:'旧器の採掘地点', color:'#ffe0a0' },
  { id:'surface_shop', kind:'facility', label:'商店の入口', color:'#b6d9ff' },
  { id:'surface_armory', kind:'facility', label:'武具屋の入口', color:'#b6d9ff' },
  { id:'surface_restaurant', kind:'facility', label:'レストランの入口', color:'#b6d9ff' },
  { id:'l1_castle_flag_long', kind:'model', label:'長旗', color:'#b7f7e7' },
  { id:'l1_castle_metal_gate', kind:'model', label:'鉄格子', color:'#b7f7e7' },
  { id:'l1_castle_rocks', kind:'model', label:'岩塊', color:'#b7f7e7' },
  { id:'l1_castle_tower_open', kind:'model', label:'崩れた石塔', color:'#b7f7e7' },
  { id:'l1_castle_fence', kind:'model', label:'木柵', color:'#b7f7e7' },
  { id:'l1_castle_pillar', kind:'model', label:'石柱', color:'#b7f7e7' },
  { id:'l1_mini_banner', kind:'model', label:'小旗', color:'#b7f7e7' },
  { id:'l1_mini_rocks', kind:'model', label:'小岩', color:'#b7f7e7' },
  { id:'environment_model_1785390359_0', kind:'model', label:'シラカバ', color:'#b7f7e7' },
];
export const objectAssets = new Map(objectCatalog.map(asset=>[asset.id,asset]));
