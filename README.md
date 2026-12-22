# Slop Engine

The sandbox draws a rotating cube with a warm front face and a
cool back face. It spins around its local Y axis once every eight seconds.
A fixed tilt makes the top visible. Each face samples the same 8×8
checkerboard. A red texel marks the top-left corner in UV space.

Hold N to display world-space normals as RGB. Each face has a single
normal. As the cube rotates, its world direction changes and so does its
color. Release N to restore the textures.

Hold F to see neighboring texels blend with `LINEAR` filtering. Release F
to return to `NEAREST`. To test addressing,
multiply `input.uv` by 2 in the HLSL `Sample` call and compare
`CLAMP_TO_EDGE` with `REPEAT` in the sampler.

In `create_cube_pipeline()`, try `FillMode::LINE` to see the two triangles
on each visible face. Then change `CullMode::BACK` to `CullMode::NONE` to
see the far edges too. Restore `FillMode::FILL` to see how depth testing
keeps the nearest surface visible even with culling disabled.

Use W/A/S/D to move the camera relative to the screen. Q turns the camera
counterclockwise and E turns it clockwise. The scene turns the opposite way.
Z moves forward and X moves backward. R resets position and rotation
while keeping the current projection and animation.

Press P to switch between perspective (default) and orthographic projection.
Move forward in each mode. Perspective makes the cube appear larger.
Orthographic projection keeps its size constant until clipping occurs.

Close the window to exit.

## Build and run

Use CMake 3.24 or newer and a C++23 compiler. Git pins the three library
dependencies under `submodule/`. SDL 3.2.30 builds as a static library,
GLM 1.0.3 supplies math headers, and stb supplies `stb_image.h` 2.34.

For a new checkout, clone with `git clone --recurse-submodules https://github.com/Newt6611/SlopEngine.git`.
For an existing checkout, run the following from the project root after
pulling changes to the pinned revisions.

```sh
git submodule update --init --recursive
```

Install [DXC](https://github.com/microsoft/DirectXShaderCompiler) with SPIR-V
support. macOS also requires [SPIRV-Cross](https://github.com/KhronosGroup/SPIRV-Cross).
CMake searches PATH and the Vulkan SDK bin directory for `dxc` and
`spirv-cross`. For a custom installation, pass `-Ddxc_executable=/path/to/dxc`
and, on macOS, `-Dspirv_cross_executable=/path/to/spirv-cross` at configure time.

Run these commands from the project root.

```sh
cmake -S . -B build
cmake --build build
./build/sandbox/sandbox
```

With Visual Studio's default multi-configuration generator, run
`build\sandbox\Debug\sandbox.exe` after building.

## Load textures

By default, CMake copies `sandbox/textures/checker.png` into the
`textures/` directory beside the executable. To try a different PNG or
JPEG without rebuilding, pass a path relative to your working directory
or an absolute path.

```sh
./build/sandbox/sandbox "/path/to/photo.jpg"
```

An optional second path supplies a detail texture. Both images use the
same UVs. The fragment shader multiplies base color, detail color and
vertex tint. A white 1×1 detail texture preserves the original appearance
when the second path is omitted. Hold F to switch both bindings to linear
filtering.

```sh
./build/sandbox/sandbox "/path/to/photo.jpg" sandbox/textures/checker.png
```

`slop::load_image()` decodes PNG or JPEG into an `Image` containing width,
height and tightly packed RGBA8 bytes. It needs no GPU device.
The sandbox creates both sampled textures and schedules their uploads.
The cube maps the full image to each square face, so a non-square image
will stretch. Its vertex colors tint the texture. To see the image colors
alone, return `base` from
`fragment_main` and rebuild.

## Cube shaders

Edit `sandbox/shaders/cube.hlsl` and rebuild the sandbox. CMake compiles
`vertex_main` and `fragment_main` separately. Each stage produces files
named `cube.vert.*` or `cube.frag.*` under `shaders/` beside the executable.

| Backend | Build steps | File |
| --- | --- | --- |
| Vulkan | DXC to SPIR-V | `.spv` |
| Direct3D 12 on Windows | DXC to DXIL | `.dxil` |
| Metal on macOS | DXC to SPIR-V, then SPIRV-Cross to MSL | `.msl` |

The Metal driver compiles the generated MSL source when the shader is
created. DXC and SPIRV-Cross are only needed at build time. Keep the
generated shader directory with the executable when moving it.

## Device and resource ownership

The sandbox selects the GPU backend with `slop::create_device(slop::Backend::SDL)`.
The device creates resources and command buffers through the public RHI
interfaces. Each factory returns a `std::unique_ptr` owned by the caller.
Keep the device alive until its resources are destroyed and the window
alive until its swapchain is destroyed. Use resources from the same device
when uploading, binding or drawing.

The sandbox owns the pipeline, two textures and two samplers. Each
`slop::Material` borrows the pipeline and stores an ordered list of
`TextureBinding` pairs. The resources must outlive the materials.
The binding count and order must match the fragment shader. The cube
uses slot 0 for the base and slot 1 for detail. Both slots can share
a sampler. Switching materials requires no additional uploads.

## Upload once, draw every frame

1. At startup, `create_cube_pipeline()` selects a supported shader format
   and loads the matching vertex and fragment files. `Vertex::get_layout()`
   describes position, color, UV and normal at offsets 0, 12, 24 and 32
   in a 44-byte vertex.
2. Each face has four vertices so it can span the entire UV range.
   The mesh allocates buffers for 24 vertices (1056 bytes) and 36 16-bit
   indices (72 bytes). Before the first draw, the sandbox records both
   copies with `Mesh::upload()` and both texture copies with `upload_to_texture()`
   in one command buffer. A single `submit()` queues all four copies.
   The CPU image can be released once its bytes have been copied to the
   transfer buffer. The mesh and textures stay alive across frames.
3. Each frame, the command buffer acquires the swapchain image. When the
   pixel dimensions change, the sandbox recreates the depth texture.
   A minimized window with no drawable image skips the pass.
4. One pass clears color and depth. `Material::bind()` binds the pipeline
   and both texture/sampler pairs in one batch. The sandbox pushes the
   MVP for positions, the rotation-only model matrix for normals and
   the normal display flag.
   `cube.draw(*pass)` binds the mesh buffers and calls `draw_indexed(36)`.
   To reuse the geometry, change the transform or texture before another draw.
   The pipeline culls back faces and uses a LESS depth test. The pass
   stores color for presentation and discards depth.
5. The pass ends at the closing brace before the command buffer is submitted.
