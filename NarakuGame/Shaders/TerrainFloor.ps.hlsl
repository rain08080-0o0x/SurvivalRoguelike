// 地形 床用のピクセルシェーダー。頂点から渡された値を使って出力色を決める。
struct PS_IN {
    /// position は 位置を保持し、関連する処理で状態や値を参照するために使う。
    float4 position : SV_POSITION;
    /// worldPosition は world 位置を保持し、length に渡すときに使う。
    float3 worldPosition : POSITION0;
    /// normal は 法線を保持し、length に渡すときに使う。
    float3 normal : NORMAL0;
    /// uv は uvを保持し、Sample に渡すときに使う。
    float2 uv : TEXCOORD0;
    /// color は 色を保持し、処理結果として呼び出し元へ返す。
    float4 color : COLOR0;
};
cbuffer Light : register(b0) {
    // directionalColor は directional 色を保持し、関連する処理で状態や値を参照するために使う。
    float4 directionalColor;
    // directionalDirection は directional 方向を保持し、normalize に渡すときに使う。
    float4 directionalDirection;
    // pointColorEnabled は 地点 色 有効を保持し、関連する処理で状態や値を参照するために使う。
    float4 pointColorEnabled[8];
    // pointPositionRange は 地点 位置 範囲を保持し、関連する処理で状態や値を参照するために使う。
    float4 pointPositionRange[8];
    // spotColorEnabled は spot 色 有効を保持し、関連する処理で状態や値を参照するために使う。
    float4 spotColorEnabled;
    // spotPositionRange は spot 位置 範囲を保持し、関連する処理で状態や値を参照するために使う。
    float4 spotPositionRange;
    // spotDirectionInnerCos は spot 方向 Inner Cosを保持し、smoothstep に渡すときに使う。
    float4 spotDirectionInnerCos;
    // spotOuterCos は spotOuterCosを保持し、smoothstep に渡すときに使う。
    float4 spotOuterCos;
    // atmosphereColorStrength は atmosphere 色 Strengthを保持し、lerp に渡すときに使う。
    float4 atmosphereColorStrength;
    // atmosphereOriginStart は atmosphere 原点 開始を保持し、length に渡すときに使う。
    float4 atmosphereOriginStart;
    // atmosphereRange は atmosphere 範囲を保持し、saturate に渡すときに使う。
    float4 atmosphereRange;
};
Texture2D terrainTexture : register(t0);
SamplerState terrainSampler : register(s0);
// 実行時の引数を受け取りこのプログラムの処理を開始する。
// テクスチャと頂点色を基に、環境光、方向光、携帯ライトの照明を合成する。
// 地形照明を計算した後に、ワールド座標から距離に応じたフォグを適用する。
float4 main(PS_IN input) : SV_TARGET {
    // color は 色を保持し、処理結果として呼び出し元へ返す。
    float4 color = terrainTexture.Sample(terrainSampler, input.uv) * input.color;
    // normal は 法線を保持し、length に渡すときに使う。
    float3 normal = length(input.normal) > 0.001f ? normalize(input.normal) : float3(0.0f, 1.0f, 0.0f);
    // directionalToLight は normalize から取得した directional To 光。dot に渡すときに使う。
    float3 directionalToLight = normalize(-directionalDirection.xyz);
    // directionalAmount は saturate から取得した directionalAmount。後続の計算や参照に使う。
    float directionalAmount = saturate((dot(normal, directionalToLight) + 0.5f) / 1.5f);
    // illumination は illuminationを保持し、saturate に渡すときに使う。
    float3 illumination = directionalColor.rgb * directionalAmount;

    [unroll]
    // pointIndexが8未満の範囲を順に処理する。各回で illuminationを更新する。
    // pointIndex は 地点 インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int pointIndex = 0; pointIndex < 8; ++pointIndex)
    {
        // toPoint は to 地点を保持し、length に渡すときに使う。
        float3 toPoint = pointPositionRange[pointIndex].xyz - input.worldPosition;
        // pointDistance は length から取得した 地点 距離。saturate に渡すときに使う。
        float pointDistance = length(toPoint);
        // pointAttenuation は pow から取得した 地点 Attenuation。後続の計算や参照に使う。
        float pointAttenuation = pow(saturate(
            1.0f - pointDistance / max(0.001f, pointPositionRange[pointIndex].w)), 2.0f);
        illumination += pointColorEnabled[pointIndex].rgb * pointColorEnabled[pointIndex].w * pointAttenuation *
            saturate((dot(normal, normalize(toPoint)) + 0.5f) / 1.5f);
    }

    // fromSpotを用意する。
    // fromSpot は fromSpotを保持し、length に渡すときに使う。
    float3 fromSpot = input.worldPosition - spotPositionRange.xyz;
    // spotDistance は length から取得した spot 距離。saturate に渡すときに使う。
    float spotDistance = length(fromSpot);
    // spotCone は smoothstep から取得した spotCone。後続の計算や参照に使う。
    float spotCone = smoothstep(spotOuterCos.x, spotDirectionInnerCos.w,
        dot(normalize(fromSpot), normalize(spotDirectionInnerCos.xyz)));
    // spotAttenuation は pow から取得した spotAttenuation。後続の計算や参照に使う。
    float spotAttenuation = pow(saturate(1.0f - spotDistance / max(0.001f, spotPositionRange.w)), 2.0f);
    // spotNdotL は saturate から取得した spotNdotL。後続の計算や参照に使う。
    float spotNdotL = saturate((dot(normal, normalize(-fromSpot)) + 0.5f) / 1.5f);
    illumination += spotColorEnabled.rgb * spotColorEnabled.w * spotCone * spotAttenuation * spotNdotL;

    // illuminationを更新する。
    illumination = saturate(illumination);
    color.rgb *= max(illumination, 0.12f);
    // atmosphereDistance は length から取得した atmosphere 距離。saturate に渡すときに使う。
    float atmosphereDistance = length(input.worldPosition - atmosphereOriginStart.xyz);
    // atmosphereAmount は saturate から取得した atmosphereAmount。lerp に渡すときに使う。
    float atmosphereAmount = saturate(
        (atmosphereDistance - atmosphereOriginStart.w) / max(0.001f, atmosphereRange.x));
    color.rgb = lerp(color.rgb, atmosphereColorStrength.rgb,
        atmosphereAmount * atmosphereColorStrength.w);
    return color;
}
