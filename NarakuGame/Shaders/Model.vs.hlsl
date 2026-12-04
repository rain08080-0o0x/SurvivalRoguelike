// モデル用の頂点シェーダー。頂点を描画座標に変換し後段に必要な値を渡す。
struct VS_IN {
	/// pos は 位置を保持し、float4 に渡すときに使う。
	float3 pos : POSITION0;
	/// normal は 法線を作業値として保持し、処理中に更新する。
	float3 normal : NORMAL0;
	/// uv は uvを作業値として保持し、処理中に更新する。
	float2 uv : TEXCOORD0;
};
struct VS_OUT {
	/// pos は 位置を保持し、float4 に渡すときに使う。
	float4 pos : SV_POSITION;
	/// normal は 法線を作業値として保持し、処理中に更新する。
	float3 normal : NORMAL0;
	/// uv は uvを作業値として保持し、処理中に更新する。
	float2 uv : TEXCOORD0;
};
// 実行時の引数を受け取りこのプログラムの処理を開始する。
VS_OUT main(VS_IN vin) {
	// vout は voutを保持し、処理結果として呼び出し元へ返す。
	VS_OUT vout;
	vout.pos = float4(vin.pos, 1.0f);
	vout.pos.z += 0.5f;
	vout.pos.y -= 0.8f;
	vout.normal = vin.normal;
	vout.uv = vin.uv;
	return vout;
}
