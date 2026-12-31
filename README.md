<p align="center">
  <img src="docs/images/slop.png" width="200" alt="Slop Engine’s mint-green slime mascot wearing a cube">
</p>

# Slop Engine

The name **Slop Engine** comes from the phrase “AI slop.” I use AI to write
the code while I learn graphics programming and build an engine for my own games.

![King Hunt’s main menu in the Slop Editor, with the scene hierarchy on the left and the component inspector on the right](docs/images/kinghunt_editor.png)

## How it works

The engine is built around [Flecs](https://github.com/SanderMertens/flecs).
A game and the engine share a world. Entities hold components, and systems
process them in phases. You can import just the modules your game needs.

I like working **code-first**. For example, here’s how the
[animation example](examples/animation/main.cpp) sets up its camera in C++23
after creating the app and importing the render module.

```cpp
auto& world = app.GetWorld();
auto camera = world.entity();
camera.ensure<slop::Transform>().Position.z = 10;
camera.ensure<slop::Camera>().SetOrthographic(6.5f, 0.1f, 100);
camera.add<slop::ActiveCamera>();
```

There’s also a standalone [editor](editor/) for working with scenes, prefabs,
animations and particle effects. It reads and writes YAML-based `.slop` files.
The animation example defines its jump in C++. Open [jump.slop](examples/animation/jump.slop)
in the editor to explore a file-based version of the animation.

For graphics, Slop uses **WebGPU** through [Dawn Native](https://github.com/google/dawn).
[Slang](https://github.com/shader-slang/slang) compiles shaders in the app.
SDL3 handles windows and input. The editor and windowed examples currently
require **macOS with Metal**.

The optional [network module](engine/network/) supports direct IP multiplayer with Valve GameNetworkingSockets.

## Build and run

You’ll need Git, CMake 3.24 or newer, Python 3 and a C++23 compiler.
On macOS, install the Xcode Command Line Tools.

### 1. Get the source and dependencies

```sh
git clone https://github.com/Newt6611/SlopEngine.git
cd SlopEngine
git submodule update --init
git submodule update --init --recursive -- submodule/slang
```

For Metal on macOS, fetch these four Dawn dependencies.

```sh
git -C submodule/dawn submodule update --init --depth 1 -- \
  third_party/abseil-cpp third_party/spirv-headers/src \
  third_party/jinja2 third_party/markupsafe
```

On other platforms, use the following command in place of the Metal step.
The windowless Dawn tests still need a supported GPU.

```sh
python3 submodule/dawn/tools/fetch_dawn_dependencies.py --directory submodule/dawn
```

### 2. Build

Run from the repository root. The first build compiles both Dawn and Slang
from source, so it can take a while.

```sh
cmake -S . -B build
cmake --build build --parallel 4
```

### 3. Try an example or open the editor

Run any of these commands from the repository root on macOS.

```sh
./build/examples/rhi/rhi_example --triangle
./build/examples/sandbox/sandbox
./build/examples/animation/animation_example
./build/examples/physics_2d/physics_2d_example
./build/examples/physics_3d/physics_3d_example
./build/editor/editor examples/animation/jump.slop
./build/editor/editor build/examples/physics_3d/physics_3d.slop
```

To run the tests, use `ctest --test-dir build --output-on-failure`.

## Examples

If you’re here for graphics programming, start with the triangle in
[`examples/rhi/`](examples/rhi/). Run it again without `--triangle` to see
how vertex and index buffers, a texture and uniforms turn it into a moving quad.

| Source | What to explore |
| --- | --- |
| [RHI](examples/rhi/) | Draw calls, buffers, textures and shaders |
| [Sandbox](examples/sandbox/) | A 3D shader ball with normal mapping, lighting and shadows |
| [2D](examples/2d/) | Sprite batching, texture atlases and post-processing |
| [3D physics](examples/physics_3d/) | Left-click to throw balls at the crates. Fly with WASD and Q/E, hold the right mouse button to look, and press R to reset. |
| [2D physics](examples/physics_2d/) | A/D push, Space jumps, S stops and R resets. Switch casts with 1–3, hold Q/E for overlap queries and toggle debug drawing with F6. |
| [Animation](examples/animation/) | One clip played at three different speeds |
| [Particles](examples/particles/) | Particle emitters and timed effects |
| [UI](examples/ui/) | Buttons, stack layouts and canvas drawing |
| [Audio](examples/audio/) | Play a WAV file through a Flecs entity |

See the [engine reference](REFERENCE.md) for controls, editor workflows,
asset formats and rendering details.

## Dependencies

The [Git submodule list](.gitmodules) tracks these libraries under `submodule/`.

| Library | Role |
| --- | --- |
| [Box2D](https://github.com/erincatto/box2d) | Optional 2D physics world |
| [Jolt Physics](https://github.com/jrouwe/JoltPhysics) | Optional 3D physics world |
| [Flecs](https://github.com/SanderMertens/flecs) | Entity component system, scheduling and reflection |
| [Dawn](https://github.com/google/dawn) | Native WebGPU implementation |
| [Slang](https://github.com/shader-slang/slang) | Shader compilation |
| [SDL3](https://github.com/libsdl-org/SDL) | Windows, events and input |
| [GLM](https://github.com/g-truc/glm) | Vector and matrix math |
| [cgltf](https://github.com/jkuhlmann/cgltf) and [MikkTSpace](https://github.com/mmikk/MikkTSpace) | glTF import and tangent generation |
| [stb](https://github.com/nothings/stb) | Image loading and font rasterization |
| [miniaudio](https://github.com/mackron/miniaudio) | Audio playback |
| [Dear ImGui](https://github.com/ocornut/imgui) | Editor interface |
| [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo) | 2D transform handles (W Translate, R Rotate, S Scale) |
| [yaml-cpp](https://github.com/jbeder/yaml-cpp) and [simdjson](https://github.com/simdjson/simdjson) | YAML assets and JSON localization files |
| [spdlog](https://github.com/gabime/spdlog) | Logging |
