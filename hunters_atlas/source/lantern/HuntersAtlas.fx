// Hunter's Atlas for Lantern Engine: puts the map, drawn by hunters_atlas.addon64, over the picture.
// The add-on switches this technique on only while the map (or its tile in the pause menu) is showing.
uniform float HdrPaperWhite <
    ui_label = "HDR only: brightness of the map's white (nits)"; ui_type = "drag"; ui_min = 80.0; ui_max = 500.0; ui_step = 1.0;
> = 200.0;
texture AtlasTexture : HUNTERS_ATLAS;
sampler AtlasSampler { Texture = AtlasTexture; MinFilter = POINT; MagFilter = POINT; MipFilter = POINT; };

void AtlasVS(uint id : SV_VertexID, out float4 position : SV_Position, out float2 uv : TEXCOORD)
{
    uv = float2(id == 2 ? 2.0 : 0.0, id == 1 ? 2.0 : 0.0);
    position = float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}
// BUFFER_COLOR_SPACE: 2 = scRGB (linear BT.709, 1 = 80 nits), 3 = HDR10 (PQ, BT.2020); anything else is SDR.
float3 AtlasColour(float3 c)
{
#if BUFFER_COLOR_SPACE == 3
    c = pow(saturate(c), 2.2);
    c = float3(dot(c, float3(0.627404, 0.329283, 0.043313)), dot(c, float3(0.069097, 0.919540, 0.011362)), dot(c, float3(0.016391, 0.088013, 0.895595)));
    float3 y = pow(saturate(c * (HdrPaperWhite / 10000.0)), 0.1593017578125);
    return pow((0.8359375 + 18.8515625 * y) / (1.0 + 18.6875 * y), 78.84375);
#elif BUFFER_COLOR_SPACE == 2
    return pow(saturate(c), 2.2) * (HdrPaperWhite / 80.0);
#else
    return c;
#endif
}
// The map's picture is premultiplied by its alpha.
float4 AtlasPS(float4 position : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    float4 map = tex2D(AtlasSampler, uv);
    if (map.a <= 0.0) discard;
    return float4(AtlasColour(map.rgb / map.a) * map.a, map.a);
}
technique HuntersAtlas < ui_label = "Hunter's Atlas"; >
{
    pass { VertexShader = AtlasVS; PixelShader = AtlasPS; BlendEnable = true; SrcBlend = ONE; DestBlend = INVSRCALPHA; }
}
