// Full-screen-quad presenter for the game picture: placement from the constant buffer, optional scanlines.
cbuffer Params : register(b0) {
    float4 rect; // NDC: left, top, right, bottom
    float4 info; // x = source height in pixels, y = scanlines on (0/1), z = overlay draw (0/1), w = darken (0 none .. 1 black)
};
Texture2D tex : register(t0);
SamplerState samp : register(s0);

struct VSOut { float4 pos : SV_Position; float2 uv : TEXCOORD0; };

VSOut VSMain(uint id : SV_VertexID) {
    VSOut o;
    float u = float(id & 1), v = float(id >> 1);
    o.pos = float4(lerp(rect.x, rect.z, u), lerp(rect.y, rect.w, v), 0.0, 1.0);
    o.uv = float2(u, v);
    return o;
}

float4 PSMain(VSOut i) : SV_Target {
    if (info.z > 0.5) return tex.Sample(samp, i.uv); // the overlay: straight alpha, blended by the output merger
    float3 c = tex.Sample(samp, i.uv).rgb;
    if (info.y > 0.5) {
        float s = 0.5 + 0.5 * cos(i.uv.y * info.x * 6.2831853);
        c *= 0.7 + 0.3 * s; // a dark band between source lines
    }
    return float4(c * (1.0 - info.w), 1.0);
}
