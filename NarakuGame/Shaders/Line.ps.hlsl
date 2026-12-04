// 線用のピクセルシェーダー。頂点から渡された値を使って出力色を決める。
struct PS_IN {
	/// pos は 位置を保持し、関連する処理で状態や値を参照するために使う。
	float4 pos : SV_POSITION;
	/// color は 色を保持し、処理結果として呼び出し元へ返す。
	float4 color : COLOR0;
};
// 実行時の引数を受け取りこのプログラムの処理を開始する。
float4 main(PS_IN pin) : SV_TARGET0 {
	return pin.color;
}
