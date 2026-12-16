// Fog用のピクセルシェーダー。頂点から渡された値を使って出力色を決める。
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
	float4 objSpecular;
};
cbuffer Light : register(b1)
{
	// lightDiffuse は 光 Diffuseを保持し、関連する処理で状態や値を参照するために使う。
	float4 lightDiffuse;
	// lightDir は 光 Dirを保持し、normalize に渡すときに使う。
	float4 lightDir;
};
cbuffer Camera : register(b2)
{
	// cameraPos は カメラ 位置を保持し、length に渡すときに使う。
	float4 cameraPos;
};
cbuffer Param : register(b3)
{
	// fogColor は fog 色を保持し、lerp に渡すときに使う。
	float4 fogColor;
	// fogStart は fog 開始を保持し、saturate に渡すときに使う。
	float fogStart;
	// fogRange は fog 範囲を保持し、saturate に渡すときに使う。
	float fogRange;
	float2 dummy;
};
Texture2D tex : register(t0);
SamplerState samp : register(s0);
// 実行時の引数を受け取りこのプログラムの処理を開始する。
float4 main(PS_IN pin) : SV_TARGET
{
	// color は float4 から取得した 色。処理結果として呼び出し元に返す。
	float4 color = float4(1.0f, 1.0f, 1.0f, 1.0f);

	if(objAmbient.a >= 1.0f)
		color = tex.Sample(samp, pin.uv);
	// N は normalize から取得した N。dot に渡すときに使う。
	float3 N = normalize(pin.normal);
	// L は normalize から取得した L。dot に渡すときに使う。
	float3 L = normalize(-lightDir);
	// dotNL は saturate から取得した dotNL。saturate に渡すときに使う。
	float dotNL = saturate((dot(N, L) + 0.5f) / 1.5f);
	// diffuse は diffuseを保持し、saturate に渡すときに使う。
	float3 diffuse = objDiffuse.rgb * lightDiffuse.rgb;
	// ambient は ambientを保持し、saturate に渡すときに使う。
	float3 ambient = objAmbient.rgb * lightDiffuse.rgb;
	color.rgb *= saturate(diffuse * dotNL + ambient);
	// vLen は length から取得した vLen。saturate に渡すときに使う。
	float vLen = length(pin.wPos.xyz - cameraPos.xyz);
	color.rgb = lerp(color.rgb, fogColor.rgb, saturate((vLen - fogStart) / fogRange));
	return color;
}
