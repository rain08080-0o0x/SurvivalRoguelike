// Lambert用のピクセルシェーダー。頂点から渡された値を使って出力色を決める。
struct PS_IN {
	/// pos は 位置を保持し、関連する処理で状態や値を参照するために使う。
	float4 pos : SV_POSITION;
	/// normal は 法線を保持し、normalize に渡すときに使う。
	float3 normal : NORMAL0;
	/// uv は uvを保持し、Sample に渡すときに使う。
	float2 uv : TEXCOORD0;
	/// color は 色を保持し、処理結果として呼び出し元へ返す。
	float4 color : COLOR0;
	/// wPos は w 位置を保持し、length に渡すときに使う。
	float4 wPos : POSITION0;
};
cbuffer Material : register(b0)
{
	float4 objDiffuse;
	// objAmbient は objAmbientを保持し、条件を満たすか判定するために使う。
	float4 objAmbient;
	// objSpecular は objSpecularを保持し、pow に渡すときに使う。
	float4 objSpecular;
};
cbuffer Light : register(b1)
{
	// lightDiffuse は 光 Diffuseを保持し、関連する処理で状態や値を参照するために使う。
	float4 lightDiffuse;
	// lightDir は 光 Dirを保持し、normalize に渡すときに使う。
	float4 lightDir;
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
	// atmosphereRange は atmosphere 範囲を保持し、条件を満たすか判定するために使う。
	float4 atmosphereRange;
};
Texture2D tex : register(t0);
SamplerState samp : register(s0);
// 実行時の引数を受け取りこのプログラムの処理を開始する。
float4 main(PS_IN pin, bool frontFace : SV_IsFrontFace) : SV_TARGET
{
	// color は float4 から取得した 色。処理結果として呼び出し元に返す。
	float4 color = float4(1.0f, 1.0f, 1.0f, 1.0f);

	if(objAmbient.a >= 1.0f)
		color = tex.Sample(samp, pin.uv);
	// N は Nを保持し、dot に渡すときに使う。
	float3 N = normalize(pin.normal) * (frontFace ? 1.0f : -1.0f);
	// L は normalize から取得した L。dot に渡すときに使う。
	float3 L = normalize(-lightDir);
	// dotNL は saturate から取得した dotNL。後続の計算や参照に使う。
	float dotNL = saturate((dot(N, L) + 0.5f) / 1.5f);
	// illumination は illuminationを保持し、saturate に渡すときに使う。
	float3 illumination = lightDiffuse.rgb * dotNL;
	[unroll]
	// pointIndexが8未満の範囲を順に処理する。各回で illuminationを更新する。
	// pointIndex は 地点 インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
	for (int pointIndex = 0; pointIndex < 8; ++pointIndex)
	{
		// toPoint は to 地点を保持し、length に渡すときに使う。
		float3 toPoint = pointPositionRange[pointIndex].xyz - pin.wPos.xyz;
		// pointDistance は length から取得した 地点 距離。saturate に渡すときに使う。
		float pointDistance = length(toPoint);
		// pointAttenuation は pow から取得した 地点 Attenuation。後続の計算や参照に使う。
		float pointAttenuation = pow(saturate(
			1.0f - pointDistance / max(0.001f, pointPositionRange[pointIndex].w)), 2.0f);
		illumination += pointColorEnabled[pointIndex].rgb * pointColorEnabled[pointIndex].w * pointAttenuation *
			saturate((dot(N, normalize(toPoint)) + 0.5f) / 1.5f);
	}

	// fromSpot は fromSpotを保持し、length に渡すときに使う。
	float3 fromSpot = pin.wPos.xyz - spotPositionRange.xyz;
	// spotDistance は length から取得した spot 距離。saturate に渡すときに使う。
	float spotDistance = length(fromSpot);
	// spotCone は smoothstep から取得した spotCone。後続の計算や参照に使う。
	float spotCone = smoothstep(spotOuterCos.x, spotDirectionInnerCos.w,
		dot(normalize(fromSpot), normalize(spotDirectionInnerCos.xyz)));
	// spotAttenuation は pow から取得した spotAttenuation。後続の計算や参照に使う。
	float spotAttenuation = pow(saturate(1.0f - spotDistance / max(0.001f, spotPositionRange.w)), 2.0f);
	illumination += spotColorEnabled.rgb * spotColorEnabled.w * spotCone * spotAttenuation *
		saturate((dot(N, normalize(-fromSpot)) + 0.5f) / 1.5f);
	illumination = saturate(illumination);
	// baseColor は base 色を保持し、saturate に渡すときに使う。
	float3 baseColor = color.rgb * objDiffuse.rgb * (objAmbient.a < 0.0f ? pin.color.rgb : float3(1, 1, 1));
	color.rgb = saturate(baseColor * max(illumination, 0.015f));
	color.rgb += objSpecular.rgb * illumination *
		pow(saturate(max(illumination.r, max(illumination.g, illumination.b))),
		max(0.01f, objSpecular.a) * 0.5f) * 0.5f;
	// atmosphereDistance は length から取得した atmosphere 距離。clip に渡すときに使う。
	float atmosphereDistance = length(pin.wPos.xyz - atmosphereOriginStart.xyz);

	if (objAmbient.a < 0.0f && atmosphereRange.y > 0.0f) clip(atmosphereRange.y - atmosphereDistance);
	// atmosphereAmount は saturate から取得した atmosphereAmount。smoothstep に渡すときに使う。
	float atmosphereAmount = saturate(
		(atmosphereDistance - atmosphereOriginStart.w) / max(0.001f, atmosphereRange.x));
	if (atmosphereRange.y > 0.0f)
		atmosphereAmount = smoothstep(0.0f, 1.0f, atmosphereAmount);
	color.rgb = lerp(color.rgb, atmosphereColorStrength.rgb,
		atmosphereAmount * atmosphereColorStrength.w);
	return color;
}
