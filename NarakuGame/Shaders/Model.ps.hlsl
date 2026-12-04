// モデル用のピクセルシェーダー。頂点から渡された値を使って出力色を決める。
struct PS_IN {
	/// pos は 位置を保持し、関連する処理で状態や値を参照するために使う。
	float4 pos : SV_POSITION;
	/// normal は 法線を保持し、関連する処理で状態や値を参照するために使う。
	float3 normal : NORMAL0;
	/// uv は uvを保持し、処理結果として呼び出し元へ返す。
	float2 uv : TEXCOORD0;
};
Texture2D tex : register(t0);
SamplerState samp : register(s0);
// 実行時の引数を受け取りこのプログラムの処理を開始する。
float4 main(PS_IN pin) : SV_TARGET
{
	return tex.Sample(samp, pin.uv);
}
