[[vk::binding(0, 1)]]
cbuffer CameraUniform : register(b0, space1) {
    column_major float4x4 ViewProjection;
};

struct VertexOutput {
    float4 Position : SV_Position;
    float4 Color : COLOR0;
};

[shader("vertex")]
VertexOutput VertexMain(float2 position : TEXCOORD0, float4 color : TEXCOORD1) {
    VertexOutput output;
    output.Position = mul(ViewProjection, float4(position, 0.0f, 1.0f));
    output.Color = color;
    return output;
}

[shader("fragment")]
float4 FragmentMain(VertexOutput input) : SV_Target0 {
    return input.Color;
}
