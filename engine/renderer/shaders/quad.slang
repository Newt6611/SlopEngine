[[vk::binding(0, 2)]]
Sampler2D<float4> Image : register(t0, space2) : register(s0, space2);

struct VertexOutput {
    float4 Position : SV_Position;
    float2 UV : TEXCOORD0;
};

[shader("vertex")]
VertexOutput VertexMain(float2 position : TEXCOORD0, float2 uv : TEXCOORD1) {
    VertexOutput output;
    output.Position = float4(position, 0.0, 1.0);
    output.UV = uv;
    return output;
}

[shader("fragment")]
float4 FragmentMain(VertexOutput input) : SV_Target0 {
    return Image.Sample(input.UV);
}
