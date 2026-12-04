// 地形 床用の頂点シェーダー。頂点を描画座標に変換し後段に必要な値を渡す。
struct VS_IN {
    /// position は 位置を保持し、float4 に渡すときに使う。
    float3 position : POSITION0;
    /// normal は 法線を作業値として保持し、処理中に更新する。
    float3 normal : NORMAL0;
    /// uv は uvを作業値として保持し、処理中に更新する。
    float2 uv : TEXCOORD0;
    /// color は 色を作業値として保持し、処理中に更新する。
    float4 color : COLOR0;
};
struct VS_OUT {
    /// position は 位置を保持し、float4 に渡すときに使う。
    float4 position : SV_POSITION;
    /// worldPosition は world 位置を作業値として保持し、処理中に更新する。
    float3 worldPosition : POSITION0;
    /// normal は 法線を作業値として保持し、処理中に更新する。
    float3 normal : NORMAL0;
    /// uv は uvを作業値として保持し、処理中に更新する。
    float2 uv : TEXCOORD0;
    /// color は 色を作業値として保持し、処理中に更新する。
    float4 color : COLOR0;
};
cbuffer Matrix : register(b0) {
    // view は ビューを保持し、mul に渡すときに使う。
    float4x4 view;
    // projection は projectionを保持し、mul に渡すときに使う。
    float4x4 projection;
};
// 実行時の引数を受け取りこのプログラムの処理を開始する。
VS_OUT main(VS_IN input) {
    // output は outputを保持し、処理結果として呼び出し元へ返す。
    VS_OUT output;
    output.position = mul(float4(input.position, 1.0f), view);
    output.position = mul(output.position, projection);
    output.worldPosition = input.position;
    output.normal = input.normal;
    output.uv = input.uv;
    output.color = input.color;
    return output;
}
