// CafeScale CAS - AMD FidelityFX Contrast-Adaptive Sharpening for Dolphin 2503
// Eliminates Wii/GC low-res blur and pixelation without ringing artifacts.

void main()
{
	float2 uv = GetCoordinates();
	float2 inv = GetInvResolution();

	float3 b = SampleLocation(uv + float2( 0.0, -inv.y)).rgb;
	float3 d = SampleLocation(uv + float2(-inv.x,  0.0)).rgb;
	float4 center = SampleLocation(uv);
	float3 e = center.rgb;
	float3 f = SampleLocation(uv + float2( inv.x,  0.0)).rgb;
	float3 h = SampleLocation(uv + float2( 0.0,  inv.y)).rgb;

	// Approximate luma using green-weighted sum (fast CAS metric)
	float mn = min(min(min(d.g, e.g), min(f.g, b.g)), h.g);
	float mx = max(max(max(d.g, e.g), max(f.g, b.g)), h.g);

	float amp = clamp(min(mn, 1.0 - mx) / max(mx, 1e-4), 0.0, 1.0);
	amp = sqrt(amp);

	// Peak sharpness = -1 / mix(8.0, 5.0, sharpness) with sharpness = 0.85
	float w = amp * (-1.0 / 5.45);
	float3 out_col = clamp((b * w + d * w + f * w + h * w + e) / (1.0 + 4.0 * w), 0.0, 1.0);

	SetOutput(float4(out_col, center.a));
}
