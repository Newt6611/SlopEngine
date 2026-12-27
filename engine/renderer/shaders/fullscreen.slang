struct VertexOutput {
    float4 Position : SV_Position;
    float2 UV : TEXCOORD0;
};

[shader("vertex")]
VertexOutput VertexMain(uint vertex_id : SV_VertexID) {
    // The visible rectangle covers UV [0, 1] inside this oversized triangle.
    float2 uv = float2(vertex_id == 1 ? 2.0f : 0.0f, vertex_id == 2 ? 2.0f : 0.0f);
    VertexOutput output;
    output.Position = float4(uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f, 0.0f, 1.0f);
    output.UV = uv;
    return output;
}
