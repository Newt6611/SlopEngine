# Slop Engine

The sandbox loads `models/assembly.glb` beside the executable by default.
The box and two rings rotate together once every eight seconds. They
share an 8×8 checkerboard with a red texel at the top-left corner.

Hold N to display world-space normals as RGB. Compare the flat faces of
the box with the smooth rings. Release N to restore the textures.

Hold F to see neighboring texels blend with `LINEAR` filtering. Release F
to return to `NEAREST`. To test addressing,
multiply `input.uv` by 2 in the HLSL `Sample` call and compare
`CLAMP_TO_EDGE` with `REPEAT` in the sampler.

In `create_mesh_pipeline()`, try `FillMode::LINE` to see the triangles
on each mesh. Then change `CullMode::BACK` to `CullMode::NONE` to
see the far edges too. Restore `FillMode::FILL` to see how depth testing
keeps the nearest surface visible even with culling disabled.

Use W/A/S/D to move the camera relative to the screen. Q turns the camera
counterclockwise and E turns it clockwise. The scene turns the opposite way.
Z moves forward and X moves backward. R resets position and rotation
while keeping the current projection and animation.

Press P to switch between perspective (default) and orthographic projection.
Move forward in each mode. Perspective makes the model appear larger.
Orthographic projection keeps its size constant until clipping occurs.

Close the window to exit.

## Build and run

Use CMake 3.24 or newer and a C++23 compiler. Git pins the four library
dependencies under `submodule/`. SDL 3.2.30 builds as a static library,
GLM 1.0.3 supplies math headers, stb supplies `stb_image.h` 2.34 and
cgltf reads glTF 2.0 geometry.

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

## Import a static model

The sandbox loads its model directly in `sandbox/main.cpp`. CMake copies
`sandbox/models/assembly.glb` beside the executable under `models/`.

```cpp
auto data = slop::load_gltf_model(asset_path("models/assembly.glb"));
```

In Blender, select the objects and their parents, then export the selection as glTF 2.0 with normals and UVs enabled and compression off.
For separate glTF files, keep external buffers at the relative paths
specified in the JSON. Use trusted local files.

`load_gltf_model()` returns CPU-side `ModelData` with meshes, nodes and
root indices. It selects the default scene, falling back to the first
scene. Files without scenes use parentless nodes. Mesh-only files get
one identity node per mesh.

The assembly sample has a rotated parent with three children. The box
uses mesh 0 and both rings use mesh 1. `Model` evaluates the static
hierarchy once using `parent * local`. It owns two GPU meshes and keeps
three instances. `Model::queue_upload()` queues both meshes. Each frame
the sandbox draws four times. The box has two primitives and each ring
draws once using the same ring buffers with a different transform.
The preview fits all instances together.

Each mesh shares one vertex buffer and one index buffer across its
primitives. Each primitive retains its material index and index range.
The box draws 24 indices starting at 0 for the coral sides and 12 starting
at 24 for the teal caps. Offsets count indices, not bytes.
The importer reads POSITION, NORMAL, TEXCOORD_0 and RGB from COLOR_0.
Missing normals produce flat triangles. Missing UVs use (0, 0) and
missing colors use white. The 16-bit limit of 65,536 vertices applies
per mesh after combining or splitting triangles.

The importer reads the RGB tint from glTF `baseColorFactor`, defaulting
to white. The sandbox shares a pipeline and texture bindings across tints.
Embedded textures, transparency, other PBR properties, skinning, animation,
morph targets and required glTF extensions remain outside this scope.

## Load textures

CMake copies `sandbox/textures/checker.png` beside the executable under
`textures/`. The fragment shader multiplies the checkerboard, a white
1×1 detail texture, vertex tint and material tint. Hold F to switch to linear filtering.

`slop::load_image()` decodes PNG or JPEG into an `Image` containing width,
height and tightly packed RGBA8 bytes. It needs no GPU device.
The sandbox creates both sampled textures and schedules their uploads.
The model's UVs determine how the image wraps around each mesh. To see
the base image without tint or detail, return `base` from
`fragment_main` and rebuild.

## Mesh shaders

Edit `sandbox/shaders/mesh.hlsl` and rebuild the sandbox. CMake compiles
`vertex_main` and `fragment_main` separately. Each stage produces files
named `mesh.vert.*` or `mesh.frag.*` under `shaders/` beside the executable.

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
The binding count and order must match the fragment shader. The sandbox
uses slot 0 for the base and slot 1 for detail. Both slots can share
a sampler. Switching materials requires no additional uploads.

## Upload once, draw every frame

1. At startup, `create_mesh_pipeline()` selects a supported shader format
   and loads the matching vertex and fragment files. `Vertex::get_layout()`
   describes position, color, UV and normal at offsets 0, 12, 24 and 32
   in a 44-byte vertex.
2. `Model::queue_upload()` queues vertex and index data for each unique
   mesh. The sandbox adds two images to the same `UploadBatch`. The batch
   borrows CPU bytes and destination references until `record()` returns.
   Keep them alive and leave the source vectors unchanged during that time.
   `record()` maps one transfer buffer, writes each payload at a four-byte
   aligned offset, unmaps it and records six copies in one `CopyPass`.
   Each copy fills a whole destination. The sandbox ends the pass and
   submits the command buffer once. The model and textures remain alive
   across frames.
3. Each frame, the command buffer acquires the swapchain image. When the
   pixel dimensions change, the sandbox recreates the depth texture.
   A minimized window with no drawable image skips the pass.
4. One pass clears color and depth. `Material::bind()` binds the pipeline
   and both texture/sampler pairs in one batch. The sandbox pushes the
   MVP for positions, the inverse transpose for normals and
   the normal display flag.
   `draw_mesh()` binds both mesh buffers once per instance. Each primitive
   pushes its color to fragment uniform slot 0 before calling
   `draw_indexed(index_count, first_index)`.
   Mirrored instances use reversed culling. Singular transforms are skipped.
   The pipeline uses a LESS depth test. The pass
   stores color for presentation and discards depth.
5. The pass ends at the closing brace before the command buffer is submitted.
