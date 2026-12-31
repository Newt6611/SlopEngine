[[vk::binding(0, 3)]]
cbuffer PickingUniform : register(b0, space3) {
    uint PickingID;
};

// The shadow vertex shader already applies the model's per-instance matrices.
[shader("fragment")]
uint FragmentMain() : SV_Target0 {
    return PickingID;
}
