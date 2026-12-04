// スプライト用の頂点シェーダー。頂点を描画座標に変換し後段に必要な値を渡す。
struct VS_IN {
	/// pos は 位置を保持し、float4 に渡すときに使う。
	float3 pos : POSITION0;
	/// uv は uvを作業値として保持し、処理中に更新する。
	float2 uv : TEXCOORD0;
};
struct VS_OUT {
	/// pos は 位置を保持し、float4 に渡すときに使う。
	float4 pos : SV_POSITION;
	/// uv は uvを作業値として保持し、処理中に更新する。
	float2 uv : TEXCOORD0;
	/// color は 色を作業値として保持し、処理中に更新する。
	float4 color : COLOR0;
};
cbuffer Matrix : register(b0) {
	// world は worldを保持し、mul に渡すときに使う。
	float4x4 world;
	// view は ビューを保持し、mul に渡すときに使う。
	float4x4 view;
	// proj は projを保持し、mul に渡すときに使う。
	float4x4 proj;
};
cbuffer Param : register(b1) {
	// offset は オフセットを保持し、関連する処理で状態や値を参照するために使う。
	float2 offset;
	// size は サイズを保持し、関連する処理で状態や値を参照するために使う。
	float2 size;
	// uvPos は uv 位置を保持し、関連する処理で状態や値を参照するために使う。
	float2 uvPos;
	// uvScale は uv 倍率を保持し、関連する処理で状態や値を参照するために使う。
	float2 uvScale;
	// color は 色を作業値として保持し、処理中に更新する。
	float4 color;
};
// 実行時の引数を受け取りこのプログラムの処理を開始する。
VS_OUT main(VS_IN vin) {
	// vout は voutを保持し、処理結果として呼び出し元へ返す。
	VS_OUT vout;
	vout.pos = float4(vin.pos, 1.0f);
	vout.pos.xy *= size;
	vout.pos.xy += offset;
	vout.pos = mul(vout.pos, world);
	vout.pos = mul(vout.pos, view);
	vout.pos = mul(vout.pos, proj);
	vout.uv = vin.uv;
	vout.uv *= uvScale;
	vout.uv += uvPos;
	vout.color = color;
	return vout;
}
