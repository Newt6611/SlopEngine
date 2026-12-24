# Slop Engine TODO

## Lighting and shadows

- [ ] Support multiple directional lights. Collect them in `RenderScene` and accumulate their lighting contributions in the fragment shader.
- [ ] Add a `CastShadows` setting to directional lights. Initially, allow at most one directional light to cast shadows so the forward pipeline can keep using a single orthographic shadow map.
- [ ] Add optional spot light shadows. Use a perspective projection with a field of view twice the outer cone half-angle.
- [ ] Add cubemap texture support to the RHI and SDL GPU backend. Support rendering to individual depth faces and sampling the cubemap in a shader.
- [ ] Add optional point light shadows. Render depth from the light position in six directions using 90° perspective projections, then sample the depth cubemap in the lighting pass.
