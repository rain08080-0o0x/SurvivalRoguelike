// 敵 Billboard用のピクセルシェーダー。頂点から渡された値を使って出力色を決める。
struct PS_IN {
    /// position は 位置を保持し、関連する処理で状態や値を参照するために使う。
    float4 position : SV_POSITION;
    /// uv は uvを保持し、Sample に渡すときに使う。
    float2 uv : TEXCOORD0;
    /// color は 色を保持し、処理結果として呼び出し元へ返す。
    float4 color : COLOR0;
};
Texture2D enemyTexture : register(t0);
SamplerState enemySampler : register(s0);
// 実行時の引数を受け取りこのプログラムの処理を開始する。
float4 main(PS_IN input) : SV_TARGET {
    // color は 色を保持し、処理結果として呼び出し元へ返す。
    float4 color = enemyTexture.Sample(enemySampler, input.uv) * input.color;
    clip(color.a - 0.01f);
    return color;
}
