# Slop Engine TODO

## Lighting and shadows

- [ ] Support multiple directional lights. Collect them in `RenderScene` and accumulate their lighting contributions in the fragment shader.
- [ ] Add a `CastShadows` setting to directional lights. Initially, allow at most one directional light to cast shadows so the forward pipeline can keep using a single orthographic shadow map.
- [ ] Add optional spot light shadows. Use a perspective projection with a field of view twice the outer cone half-angle.
- [ ] Add cubemap texture support to the RHI and SDL GPU backend. Support rendering to individual depth faces and sampling the cubemap in a shader.
- [ ] Add optional point light shadows. Render depth from the light position in six directions using 90° perspective projections, then sample the depth cubemap in the lighting pass.

## 2D rendering and gameplay

- [ ] Add `SortingLayer` and `OrderInLayer` to `SpriteRenderer`. Sort before batching and preserve draw order for transparent sprites.
- [ ] Support optional Y-sorting within a layer using each sprite's world-space pivot.
- [ ] Integrate Box2D as an optional world system with a fixed physics step, rigid bodies and colliders.
- [ ] Add tilemaps with tileset regions, layers and batching for visible tiles.
- [ ] Support custom sprite shaders and materials. Split draws when incompatible material state changes without reordering transparent sprites.
- [ ] Add opt-in build-time texture atlas packing and region metadata. Keep standalone textures available.

## Bravrook / King Hunt migration

Work toward one playable training battle first. Keep reusable platform and drawing features in Slop. Keep board coordinates, rules and screen flow in the game.

### First playable battle

- [x] Build a separate desktop entry point. Display the 8×8 training board and the six starting pieces using the original PNGs.
- [x] Expose absolute pointer position and pressed/released edges for mouse buttons and keys. Handle focus loss and window-to-drawable scaling.
- [x] Map the pointer to board tiles, highlight the hovered tile and log clicks after resizing.
- [x] Draw ordered screen-space sprites, filled rectangles, outlines and lines with `Canvas2D`. Support the 428×340 logical canvas and matching pointer conversion.
- [ ] Support dragging, swapping, cancelling and resetting the training formation.
- [ ] Game simulation: port tile and piece rules, targeting and fixed-tick battles as headless C++. Compare the first battle with the MonoGame trace, then check all 11 reference cases and their replays.
- [ ] Game presentation: start with Enter, animate movement and hits, display HP, show the result and allow a restart.

### Remaining desktop features

- [ ] Engine text: load TTFs, cache glyphs, measure, wrap and align text, and support font fallback. Check all eight locales against the existing translation files.
- [ ] Engine UI and platform: add hit testing, clipping, scrolling, text input, clipboard and fullscreen controls.
- [ ] Engine graphics: support mipmaps, linear filtering, additive blending and offscreen color targets. Port the six MonoGame effects to Slang and check alpha and color space.
- [ ] Engine audio: load WAVs, mix music and effects, and support volume, priorities and ducking.
- [ ] Game progression: port commanders, seeded draws, map objects, upgrades, bosses, rewards, shops, scoring and tutorials. Compare results against the C# verification cases.
- [ ] Game persistence: port settings and autosaves, test existing JSON saves and resume a run. Preserve seed compatibility.
- [ ] Game screens: migrate menus, deployment, shop, battle overlays and results. Check transitions, particles and packaging on the target desktop platforms.

### Browser follow-up

- [ ] Evaluate the browser rendering backend, shader and asset build, touch controls, clipboard and browser storage separately from the desktop port.
