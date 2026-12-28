struct VertexOutput {
    float4 Position : SV_Position;
    float3 Color : COLOR0;
};

[shader("vertex")]
VertexOutput VertexMain(float2 position : TEXCOORD0, float3 color : TEXCOORD1) {
    VertexOutput output;
    output.Position = float4(position, 0.0, 1.0);
    output.Color = color;
    return output;
}

[shader("fragment")]
float4 FragmentMain(VertexOutput input) : SV_Target0 {
    return float4(input.Color, 1.0);
}
