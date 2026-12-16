// タイトルの地形、水面、半透明の演出とシャドウマップを描画する。
cbuffer Frame : register(b0) {
 // float4x4 viewProjection は float4x4 ビュー Projectionを保持し、関連する処理で状態や値を参照するために使う。
 row_major float4x4 viewProjection;
 // camera は カメラを保持し、normalize に渡すときに使う。
 float4 camera;
 // float4x4 lightProjection は float4x4 光 Projectionを保持し、関連する処理で状態や値を参照するために使う。
 row_major float4x4 lightProjection;
 // effect は effectを保持し、条件を満たすか判定するために使う。
 float4 effect; // time, mode, fog strength, shadows
 float4 viewport; // width, height, wave strength, unused
};
cbuffer CampLighting : register(b1) {
 float4 impact; // x, z, time since impact, unused
 float4 lantern; // position and intensity
};
Texture2D<float> shadowMap : register(t0);
TextureCube environmentMap : register(t1);
Texture2D<float> sceneDepth : register(t2);
SamplerComparisonState shadowSampler : register(s0);
SamplerState linearSampler : register(s1);
// 着水から同じ速度で広がる2本の輪を、水面の色に重ねる。
float ImpactRipple(float radius) {
 if (impact.z < 0 || impact.z >= 2.5) return 0;
 float edge = radius - impact.z * 1.65;
 float fade = saturate(impact.z * 20) * saturate((2.5 - impact.z) * 4) * exp(-0.85 * impact.z);
 return fade * viewport.z * (exp(-170 * edge * edge) + 0.48 * exp(-170 * (edge + 0.23) * (edge + 0.23)));
}
struct Vertex { /* position は 位置を保持し、処理結果として呼び出し元へ返す。 */ float3 position:POSITION; /* normal は 法線を保持し、normalize に渡すときに使う。 */ float3 normal:NORMAL; /* color は 色を保持し、処理結果として呼び出し元へ返す。 */ float4 color:COLOR; };
struct Pixel { /* position は 位置を保持し、処理結果として呼び出し元へ返す。 */ float4 position:SV_POSITION; /* world は worldを保持し、length に渡すときに使う。 */ float3 world:TEXCOORD0; /* normal は 法線を保持し、normalize に渡すときに使う。 */ float3 normal:NORMAL; /* color は 色を保持し、処理結果として呼び出し元へ返す。 */ float4 color:COLOR; /* shadow は shadowを保持し、Shadow に渡すときに使う。 */ float4 shadow:TEXCOORD1; };
// 波の高さと傾きから水面の頂点と法線を更新する。
float3 Wave(float3 p, out float3 n) {
 // gradient は gradientを保持し、float3 に渡すときに使う。
 float2 gradient=0; /* displacement は displacementを作業値として保持し、処理中に更新する。 */ float displacement=0;
 // 波の成分数だけ異なる向きと周波数を重ね、均一な波形になるのを避ける。
 [unroll] for(int i=0;i<4;i++) {
  // direction は normalize から取得した 方向。dot に渡すときに使う。
  float2 direction=normalize(float2(0.7+i*0.3,0.8-i*0.6));
  float frequency=1.2+i*0.7;
  // phase は phaseを保持し、sin に渡すときに使う。
  float phase=dot(p.xz,direction)*frequency-effect.x*(0.9+i*0.4);
  float amplitude=0.045/(1+i)*viewport.z;
  displacement+=sin(phase)*amplitude;
  gradient+=cos(phase)*amplitude*frequency*direction;
 }
 if (impact.z >= 0 && impact.z < 2.5) {
  float2 offset = p.xz - impact.xy;
  float radius = length(offset);
  float ring = radius - impact.z * 1.65;
  float envelope = exp(-13 * ring * ring - 1.4 * impact.z) * saturate(impact.z * 20) *
                   saturate((2.5 - impact.z) * 4) * viewport.z * 0.095;
  float phase = ring * 19;
  displacement += envelope * sin(phase);
  gradient += offset / max(radius, 0.001) * envelope * (19 * cos(phase) - 26 * ring * sin(phase));
 }
 n=normalize(float3(-gradient.x,1,-gradient.y)); p.y+=displacement; return p;
}
// 地形や水面の頂点を描画座標に変換し、照明と影に使う値を渡す。
Pixel VSMain(Vertex input) {
 // output は outputを保持し、処理結果として呼び出し元へ返す。
 Pixel output; /* p は pを保持し、Wave に渡すときに使う。 */ float3 p=input.position; /* n は nを保持し、Wave に渡すときに使う。 */ float3 n=input.normal;
 if(input.color.a<0 && effect.y==0) p=Wave(p,n);
 output.position=mul(float4(p,1),viewProjection); output.world=p;
 output.normal=n; output.color=input.color; output.shadow=mul(float4(p,1),lightProjection); return output;
}
// 影の深度を記録するため、頂点を光源から見た座標に投影する。
float4 VSShadow(Vertex input):SV_POSITION { return mul(float4(input.position,1),lightProjection); }
// シャドウマップで光が届く割合を求める。無効時と範囲外では遮られていないものとして扱う。
float Shadow(float4 p) {
 if(effect.w<0.5) return 1;
 p.xyz/=p.w; /* uv は uvを保持し、any に渡すときに使う。 */ float2 uv=p.xy*float2(0.5,-0.5)+0.5;
 if(any(uv<0)||any(uv>1)||p.z<0||p.z>1)return 1;
 // value は 値を保持し、処理結果として呼び出し元へ返す。
 float value=0;
 // 中心と周囲のサンプルをXとYの両方で調べ、平均して影の境界を滑らかにする。
 [unroll]for(int y=-1;y<=1;y++)[unroll]for(int x=-1;x<=1;x++)
 value+=shadowMap.SampleCmpLevelZero(shadowSampler,uv+float2(x,y)/2048,p.z-0.0002);
 return value/9;
}
// 深度バッファの値を距離の差を比較できる線形の深度へ変換する。
float LinearDepth(float d){ return 0.2*600/(600-d*(600-0.2)); }
// 演出の透明度を位置によって変えるため、滑らかに変化する値を計算する。
float Noise(float2 p){return 0.5+0.25*sin(p.x+sin(p.y*1.3))+0.25*sin(p.y*1.7+cos(p.x*0.8));}
// 描画モードを半透明の演出と地形系に分け、形状と深度に合った色を返す。
float4 PSMain(Pixel input,bool frontFace:SV_IsFrontFace):SV_TARGET {
 // mode は モードを保持し、条件を満たすか判定するために使う。
 int mode=(int)effect.y;
 if (mode == 9) {
  float3 offset = lantern.xyz - input.world;
  float attenuation = saturate(1 - dot(offset, offset) / 32);
  return float4(input.color.rgb, lantern.w * attenuation * attenuation * 0.72);
 }
 if(mode>=2 && mode<=5 || mode==8 || mode==10) {
  // alpha は alphaを保持し、処理結果として呼び出し元へ返す。
  float alpha=input.color.a; /* uv は uvを保持し、dot に渡すときに使う。 */ float2 uv=input.normal.xy;
  if(mode==2){/* p は pを保持し、Noise に渡すときに使う。 */ float2 p=input.world.xz*0.1; alpha*=Noise(p+effect.x*float2(0.07,0.03))*Noise(p*1.7+effect.x*float2(-0.02,0.04)); alpha*=saturate(1-length(input.world.xz)/22);}
  else alpha*=pow(saturate(1-dot(uv,uv)),mode==4?2:1);
  // 水しぶきは霧より短い距離でフェードさせ、水面の近くでも輪郭を残す。
  float fade=saturate((LinearDepth(sceneDepth.Load(int3(input.position.xy,0)))-LinearDepth(input.position.z))/(mode==10?0.12:1.5));
  return float4(input.color.rgb,alpha*fade);
 }
 // 地形は面の向きに応じて法線を揃え、日光と影を反映する。水面と反射素材は環境の映り込みも混ぜる。
 float3 normal=normalize(input.normal)*(frontFace?1:-1);
 // sunlight は saturate から取得した sunlight。後続の計算や参照に使う。
 float sunlight=saturate(dot(normal,normalize(float3(-0.4,0.8,-0.3))));
 // lit は litを保持し、処理結果として呼び出し元へ返す。
 float3 lit=input.color.rgb*(float3(0.38,0.45,0.49)+sunlight*Shadow(input.shadow)*float3(0.85,0.77,0.62));
 if(input.color.a<0 || mode==7) {
  // v は normalize から取得した v。reflect に渡すときに使う。
  float3 v=normalize(camera.xyz-input.world);
  // reflection は reflectionを保持し、lerp に渡すときに使う。
  float3 reflection=environmentMap.Sample(linearSampler,reflect(-v,normal)).rgb;
  // fresnel は fresnelを保持し、lerp に渡すときに使う。
  float fresnel=0.02+0.98*pow(1-saturate(dot(normal,v)),5);
  lit=lerp(lit,reflection,mode==7?0.75:fresnel);
  if(input.color.a<0) {
   lit+=pow(saturate(dot(reflect(-normalize(float3(-0.4,0.8,-0.3)),normal),v)),64)*0.7;
   const float ring = ImpactRipple(length(input.world.xz - impact.xy));
   lit = lerp(lit, float3(0.72, 0.92, 0.97), saturate(ring * 0.64));
  }
 }
 // カメラからの距離と谷の深さでフォグを計算し、地形色へ重ねる。
 float distanceFog=1-exp(-length(camera.xyz-input.world)*0.006*effect.z);
 // カメラが深層に入った後は高さフォグの基準も下げ、近くの地形が一様に霞むのを抑える。
 float fogDepth = max(0, min(0, camera.y + 20) - input.world.y);
 float heightFog=0.65*(1-exp(-fogDepth*0.018*effect.z));
 return float4(lerp(lit,float3(0.39,0.55,0.56),saturate(1-(1-distanceFog)*(1-heightFog))),1);
}
