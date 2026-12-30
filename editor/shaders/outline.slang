[[vk::binding(0, 2)]]
Texture2D<uint> IDs : register(t0, space2);

[[vk::binding(0, 3)]]
cbuffer OutlineUniform : register(b0, space3) {
    uint SelectedID;
    int Radius;
};

[shader("fragment")]
float4 FragmentMain(float4 position : SV_Position) : SV_Target0 {
    int2 pixel = int2(position.xy);
    if (IDs.Load(int3(pixel, 0)) == SelectedID)
        discard;

    uint width, height;
    IDs.GetDimensions(width, height);
    int2 last = int2(width, height) - 1;
    for (int y = -Radius; y <= Radius; ++y) {
        for (int x = -Radius; x <= Radius; ++x) {
            int2 neighbor = clamp(pixel + int2(x, y), int2(0), last);
            if (IDs.Load(int3(neighbor, 0)) == SelectedID)
                return float4(0.063f, 0.823f, 0.474f, 1.0f);
        }
    }
    discard;
    return float4(0.0f);
}
