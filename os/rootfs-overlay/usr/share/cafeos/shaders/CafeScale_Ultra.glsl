// CafeScale Ultra - Edge Anti-Aliasing (FXAA) + FidelityFX CAS Sharpening
// Smooths 480p jagged edges like Lossless Scaling while keeping UI & textures crisp.

float3 sample_fxaa(float2 uv, float2 inv)
{
	float3 nw = SampleLocation(uv + float2(-inv.x, -inv.y)).rgb;
	float3 ne = SampleLocation(uv + float2( inv.x, -inv.y)).rgb;
	float3 sw = SampleLocation(uv + float2(-inv.x,  inv.y)).rgb;
	float3 se = SampleLocation(uv + float2( inv.x,  inv.y)).rgb;
	float3 m  = SampleLocation(uv).rgb;

	float3 luma = float3(0.299, 0.587, 0.114);
	float lNW = dot(nw, luma);
	float lNE = dot(ne, luma);
	float lSW = dot(sw, luma);
	float lSE = dot(se, luma);
	float lM  = dot(m,  luma);

	float lMin = min(lM, min(min(lNW, lNE), min(lSW, lSE)));
	float lMax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));

	float2 dir;
	dir.x = -((lNW + lNE) - (lSW + lSE));
	dir.y =  ((lNW + lSW) - (lNE + lSE));

	float dirReduce = max((lNW + lNE + lSW + lSE) * 0.03125, 0.0078125);
	float rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);
	dir = clamp(dir * rcpDirMin, float2(-6.0, -6.0), float2(6.0, 6.0)) * inv;

	float3 rgbA = 0.5 * (
		SampleLocation(uv + dir * (1.0 / 3.0 - 0.5)).rgb +
		SampleLocation(uv + dir * (2.0 / 3.0 - 0.5)).rgb);
	float3 rgbB = rgbA * 0.5 + 0.25 * (
		SampleLocation(uv - dir * 0.5).rgb +
		SampleLocation(uv + dir * 0.5).rgb);

	float lB = dot(rgbB, luma);
	return ((lB < lMin) || (lB > lMax)) ? rgbA : rgbB;
}

void main()
{
	float2 uv = GetCoordinates();
	float2 inv = GetInvResolution();

	float3 b = SampleLocation(uv + float2( 0.0, -inv.y)).rgb;
	float3 d = SampleLocation(uv + float2(-inv.x,  0.0)).rgb;
	float3 f = SampleLocation(uv + float2( inv.x,  0.0)).rgb;
	float3 h = SampleLocation(uv + float2( 0.0,  inv.y)).rgb;
	float4 raw = SampleLocation(uv);
	float3 e = sample_fxaa(uv, inv);

	float mn = min(min(min(d.g, e.g), min(f.g, b.g)), h.g);
	float mx = max(max(max(d.g, e.g), max(f.g, b.g)), h.g);
	float amp = sqrt(clamp(min(mn, 1.0 - mx) / max(mx, 1e-4), 0.0, 1.0));
	float w = amp * (-1.0 / 5.75);

	float3 out_col = clamp((b * w + d * w + f * w + h * w + e) / (1.0 + 4.0 * w), 0.0, 1.0);
	SetOutput(float4(out_col, raw.a));
}
