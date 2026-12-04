// Geometry デバッグ用のピクセルシェーダー。頂点から渡された値を使って出力色を決める。
struct PS_IN {
	/// pos は 位置を保持し、関連する処理で状態や値を参照するために使う。
	float4 pos : SV_POSITION;
	/// uv は uvを保持し、floor に渡すときに使う。
	float2 uv : TEXCOORD0;
};
// 実行時の引数を受け取りこのプログラムの処理を開始する。
float4 main(PS_IN pin) : SV_TARGET0 {
	// color は float4 から取得した 色。処理結果として呼び出し元に返す。
	float4 color = float4(1,1,1,1);
	// halfGrid は floor から取得した halfGrid。fmod に渡すときに使う。
	float2 halfGrid = floor(abs(pin.uv) * 2.0f);
	// quatGrid は floor から取得した quatGrid。fmod に渡すときに使う。
	float2 quatGrid = floor(abs(pin.uv) * 8.0f);

	// halfを用意する。
	// half は fmod から取得した half。後続の計算や参照に使う。
	float half = fmod(halfGrid.x + halfGrid.y, 2.0f);
	// quat は fmod から取得した quat。後続の計算や参照に使う。
	float quat = fmod(quatGrid.x + quatGrid.y, 2.0f);

	// color.rgbを更新する。
	color.rgb = ((half * 0.1f) * quat + 0.45f) + (1 - quat) * 0.05f;
	return color;
}
