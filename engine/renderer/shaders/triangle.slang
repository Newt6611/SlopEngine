struct VertexOutput {
    float4 Position : SV_Position;
    float3 Color : COLOR0;
};

[shader("vertex")]
VertexOutput VertexMain(uint id : SV_VertexID) {
    VertexOutput output;
    if (id == 0) {
        output.Position = float4(0.0, 0.77, 0.0, 1.0);
        output.Color = float3(1.0, 0.30, 0.06);
    } else if (id == 1) {
        output.Position = float4(-0.52, -0.68, 0.0, 1.0);
        output.Color = float3(0.01, 0.88, 0.78);
    } else {
        output.Position = float4(0.52, -0.68, 0.0, 1.0);
        output.Color = float3(0.38, 0.07, 1.0);
    }
    return output;
}

[shader("fragment")]
float4 FragmentMain(VertexOutput input) : SV_Target0 {
    return float4(input.Color, 1.0);
}
