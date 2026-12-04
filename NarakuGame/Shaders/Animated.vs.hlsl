// Animated用の頂点シェーダー。頂点を描画座標に変換し後段に必要な値を渡す。
struct VS_IN {
	/// pos は 位置を保持し、float4 に渡すときに使う。
	float3 pos : POSITION;
	/// normal は 法線を保持し、mul に渡すときに使う。
	float3 normal : NORMAL0;
	/// uv は uvを作業値として保持し、処理中に更新する。
	float2 uv : TEXCOORD0;
	/// color は 色を作業値として保持し、処理中に更新する。
	float4 color : COLOR0;
	float4 weight : WEIGHT0;
	/// index は インデックスを保持し、配列や一覧の参照位置を指定する。
	uint4 index : INDEX0;
};
struct VS_OUT {
	/// pos は 位置を保持し、float4 に渡すときに使う。
	float4 pos : SV_POSITION;
	/// normal は 法線を保持し、mul に渡すときに使う。
	float3 normal : NORMAL0;
	/// uv は uvを作業値として保持し、処理中に更新する。
	float2 uv : TEXCOORD0;
	/// color は 色を作業値として保持し、処理中に更新する。
	float4 color : COLOR0;
	/// wPos は w 位置を作業値として保持し、処理中に更新する。
	float4 wPos : POSITION0;
};
cbuffer WVP : register(b0) {
	// world は worldを保持し、mul に渡すときに使う。
	float4x4 world;
	// view は ビューを保持し、mul に渡すときに使う。
	float4x4 view;
	// proj は projを保持し、mul に渡すときに使う。
	float4x4 proj;
};
cbuffer Bone : register(b1) {
	float4x4 bone[200];
};
// 実行時の引数を受け取りこのプログラムの処理を開始する。
VS_OUT main(VS_IN vin) {
	// vout は voutを保持し、処理結果として呼び出し元へ返す。
	VS_OUT vout;
	// anime は animeを保持し、mul に渡すときに使う。
	float4x4 anime;
	anime  = bone[vin.index.x] * vin.weight.x;
	anime += bone[vin.index.y] * vin.weight.y;
	anime += bone[vin.index.z] * vin.weight.z;
	anime += bone[vin.index.w] * vin.weight.w;
	vout.pos = float4(vin.pos, 1.0f);
	vout.pos = mul(vout.pos, anime);
	vout.pos = mul(vout.pos, world);
	vout.wPos = vout.pos;
	vout.pos = mul(vout.pos, view);
	vout.pos = mul(vout.pos, proj);
	vout.normal = vin.normal;
	vout.normal = mul(vout.normal, (float3x3)anime);
	vout.normal = mul(vout.normal, (float3x3)world);
	vout.uv = vin.uv;
	vout.color = vin.color;
	return vout;
}
