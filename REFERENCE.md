# Slop Engine reference

See the [README](README.md) for the project overview, dependencies and [build instructions](README.md#build-and-run).

## Sandbox

The sandbox displays a shader ball on a pedestal. Compare the highlights on the
smooth cap with the dimples on the teal band. The dimples come from an embedded
normal map. The recessed rings and pedestal are geometry.
Resize the window to change the viewport, or close it to exit.

## Camera controls

| Input | Action |
| --- | --- |
| Hold right mouse button and move | Look around |
| W / S | Fly forward / backward along the view direction |
| A / D | Strafe left / right |
| Q / E | Move down / up along world Y |
| R | Reset position and orientation |
| Hold L | Preview the scene from the directional light |

The orthographic preview looks at the origin from 10 units toward the sun.
It spans 10 units vertically and uses the window aspect ratio. Release L to
return to the free camera. The flashlight stays with the free camera.
This preview uses the same lighting shader as the free camera.

Release the right mouse button to free the cursor. Keyboard movement works
whenever the sandbox has focus.

## Frame input

`App::Run()` polls window events and updates input once per frame.
For a manual loop, call `window.PollEvents()` and then `input.Update()`.
`GetKeyDown` and `GetMouseButtonDown` report held state. Use
`GetKeyPressed` / `GetKeyReleased` and `GetMouseButtonPressed` /
`GetMouseButtonReleased` for transitions. A quick tap can report both
in the same frame. Key repeats do not count as new presses. Losing
keyboard focus clears transitions and releases relative mouse capture.

When `HasMouseFocus()` is true, `GetMousePosition()` returns drawable
pixels from the top left, with Y increasing downward. Use the same units
from `SDLWindow::GetDrawableSize()` for hit testing on high-DPI displays.
Use `GetMouseDelta()` for relative camera controls.

## RHI geometry example

The RHI example uses Dawn's Metal backend. It uploads
four vertices with UVs, six 16-bit indices and a 2×2 sRGB texture through
`UploadBatch`. Vertex and fragment uniforms animate the quad’s horizontal
position and tint each frame. One `DrawIndexed(6)` draws it. Use `--triangle` for
the bufferless `SV_VertexID` path. Use `--sprites` to run `RenderPipeline2D` with
a moving orthographic camera. Two overlapping textures share one sprite draw
and the front sprite has 65% opacity.

Use `--mesh` to inspect `assembly.glb` through a perspective camera with depth testing.
The box uses two draws and both rings share a third instanced draw.
Use `--material` to inspect the dimpled normal map on `shader_ball.glb`.
Both previews display world-space normals tinted by vertex color, the material’s
base color factor and its sRGB base color texture. Missing textures use white,
and meshes without a normal map use their geometric normals.

Use `--lighting` to see the same shader ball under a warm directional light,
a blue point light and an orange spotlight. This preview uses the forward
renderer’s Blinn-Phong lighting and skips shadow mapping.


```sh
cmake --build build --target rhi_example
./build/examples/rhi/rhi_example
./build/examples/rhi/rhi_example --triangle
./build/examples/rhi/rhi_example --sprites
./build/examples/rhi/rhi_example --mesh
./build/examples/rhi/rhi_example --material
./build/examples/rhi/rhi_example --lighting
```

Only the Metal backend currently supports a Dawn swapchain in Slop.
The Dawn tests run without a window and require GPU access. They cover shader
compilation, uploads, offscreen rendering, depth testing, mesh instancing
and lighting with pixel readback. Shadow tests check full light, partial
occlusion and full shade using a 3×3 PCF kernel.

```sh
cmake --build build --target slop_dawn_tests
ctest --test-dir build -R '^slop\.dawn$' --output-on-failure
```

## Slop Editor

The standalone editor opens an empty workspace. Use File > New to create
a Scene or Particle 2D document. Open one or more existing version 1
`.slop` files from the command line, File > Open or the Assets browser.
The file's `type` field selects the editor for each tab.

```sh
cmake -S . -B build
cmake --build build --target editor -j8
./build/editor/editor examples/2d/firefly.slop
```

Run these commands from the repository root so the sample texture resolves.
Select Firework in Hierarchy and click sparks.slop to edit the effect, or press Preview to see
the camera. Omit the file path to start with an empty workspace.

Assets lists folders and `.slop` files starting in the working directory.
Click a folder to enter it or an asset to open or focus its tab. Refresh
rescans the current folder. Each tab keeps its own edits and selection.
Close a tab with Ctrl+W or Command+W.

Scenes with a Camera3D open in 3D. The first visible Camera3D previews the
scene through the forward pipeline, with field of view in degrees. Model3D
paths are relative to the scene file. With no visible Camera3D, the 3D view
shows isometric transform guides. Other scenes open in 2D. Both
views edit the same hierarchy and local transforms. Transform2D exposes
XY position, Z rotation in degrees and XY scale. The scene stores rotations
as XYZW quaternions. One world unit spans 40 pixels at 100% zoom.

Use + Entity or + Child in Hierarchy. In 2D, click a sprite, line or entity origin
to select it, drag to move, middle-drag to pan and scroll to zoom at the
pointer. Reset view returns to the origin. Use + Add Component in Inspector.

- Sprite2D draws a tinted rectangle. Drop a PNG or JPEG from Assets on
  Texture or type a path relative to the working directory. Size is in world units.
- Rectangle2D uses `Size`, `Color`, `CornerRadius`, `BorderWidth` and `BorderColor`.
  The border sits inside the rectangle. Radius and width are in local units
  and clamp to half the shorter side. Set the fill alpha to zero for an outline.
- Add `Button` and `ButtonStyle` to a `Rectangle2D` to preview hover, pressed
  and disabled colors. In scene **Preview**, press inside the rectangle to capture
  it. Dragging outside restores its normal colors until the pointer returns.
  Preview never fires the button callback or saves pointer state.
- Add `ButtonMotion` for vertical movement without changing the hit area.
  `HoverY` and `PressedY` use local units (+Y up). `Speed` controls hover and
  return in units per second, while `PressedSpeed` controls the down stroke.
- For a panel shadow, add a child with `Rectangle2D` and `Offset2D`. Set its
  size, radius and color independently. Button sprites use `Sprite2D` children
  with `Offset2D`. Offsets start at the parent center and positive Y points down.
- Circle2D draws a disk centered on the entity. Set `Radius` and `Color`.
  A positive `Thickness` draws a ring inward from the outer edge. Both distances
  use local units. Unequal X and Y scales produce an ellipse.
- Line2D connects local points `From` and `To` with positive Y up. Set
  `Thickness` in local units and `Color` in linear RGBA. The entity transform
  scales the whole line. Coincident endpoints or nonpositive thickness hide it.
- ParticleEmitter2D starts with inline settings. Drag a particle `.slop` from
  Assets onto its drop area to link it. The scene stores the path relative
  to its own directory. Click the filename to edit the particle. Saving it
  updates all open scenes that reference it. Reload reads external changes.
  Make local copies the current settings into the scene and breaks the link.
  Restart FX replays all emitters.
- Camera2D frames an axis-aligned view centered on its entity. A scene can
  have one camera. **Preview** shows that frame without editor guides, defaulting
  to 16 by 9 units at the origin. Stop restores the editor view. Edits during
  preview persist. Preview skips gameplay callbacks.
- **Play** runs a separate copy of the scene. Use **Pause** and **Resume** to
  control updates. **Stop** discards runtime changes. In 2D, the camera frame
  sets the canvas size at 40 logical pixels per world unit. The game receives
  input inside the viewport. For scenes with a Camera3D, use Play in the 3D tab.

### Project files

Each `.slop` file contains one UTF-8 YAML document. The editor writes vectors,
colors and quaternions on one line and skips identity transforms. A scene
entity can use `prefab: Knight` when it has no prefab overrides. Its name
defaults to its ID. Saving from the editor does not preserve YAML comments.
Localization dictionaries remain JSON.

Open a project in the editor or read the same file at game startup with
`slop::LoadProject` from `engine/app/project.h`. Paths are relative to the
project file. The editor loads the component module using the platform's
library suffix. The game can link its components directly.

```yaml
version: 1
type: project
name: Game
data:
  module: build/game_components
  assets: assets
  startup_scene: scenes/menu
  window:
    title: My Game
    width: 1280
    height: 720
    resizable: true
```

```cpp
const auto project = slop::LoadProject(manifest_path);
slop::SDLWindow window(project.Window);
// After creating the GPU device
slop::AssetManager assets(*device, project, hot_reload);
```

The editor looks up one exported function, `CreateGameModule`. Build the
same registration sources into the game executable and the editor module.
The game calls the factory directly, so the packaged game can omit the
module library. Rebuild the editor and the project module together when
the `GameModule` layout changes.

```cpp
#include "engine/app/game_module.h"

// Define these callbacks in the game project.
extern "C" slop::GameModule CreateGameModule() {
    return {.RegisterComponents = game::RegisterComponents,
            .RegisterPrefabs = game::RegisterPrefabs,
            .RegisterSystems = game::RegisterSystems,
            .OnStart = game::OnStart};
}
```

The editor calls the required `RegisterComponents` callback and the optional
`RegisterPrefabs` callback on its own Flecs worlds. Each time a project
enters Play, the editor also calls `RegisterSystems` once in the runtime world
after instantiating the scene and installing input. The 2D host supplies canvas,
UI, animation and particle support. The 3D host supplies camera, viewport and
physics resources. After system registration, the host calls the optional
`OnStart(world)` once before the first frame. Opening a scene for editing
skips both runtime callbacks. Each new Play session gets a fresh world.

Use `RegisterSystems` to install per-frame behavior and `OnStart` to create
initial game state. In `examples/physics_3d/game_module.cpp`, `OnStart`
finds the lift and camera and records the starting poses for reset.

When playing a project's 2D startup scene, the editor lets `OnStart` choose
a pipeline before creating the renderer. Leave `Pipeline` empty to use `RenderPipeline2D`.

```cpp
#include "engine/app/play_session_2d.h"

void OnStart(flecs::world& world) {
    if (auto* session = world.try_get_mut<slop::PlaySession2D>())
        session->Pipeline = std::make_unique<GameDisplay>();
}
```

The renderer takes ownership after the callback. To share a pipeline with
standalone builds, send the final pass to `frame.ColorTarget` and use
`context.NeedsSRGBEncoding()` to decide whether to encode the output in the shader.

For a 3D scene, use the same startup path as editor Play. Pass the module
once to `StartScene3D` and leave the optional module argument on `App` empty.

```cpp
#include "engine/app/runtime_3d.h"

slop::App app(window, input, assets, renderer);
auto& world = app.GetWorld();
const auto instance = slop::StartScene3D(world, scene, assets, CreateGameModule());
const auto& rendered = world.get<slop::RenderModule>().Rendering.GetScene();
return app.Run({.Scene = rendered, .MaxDeltaTime = .1f});
```

Start once per world. The first visible Camera3D becomes active. The host
provides input and viewport size. The shared runtime updates projection
before gameplay and resolves models before render extraction. Model paths
default to the asset root. Supply the scene directory as the fifth argument
for scenes in a subdirectory.

For code-first worlds without this scene startup step, pass the module as
the fifth argument to `slop::App`. Its `GameRuntime` constructor calls
`RegisterComponents`, `RegisterSystems`, then `OnStart` on the app world.
This happens before the app constructor returns. Core phases, input and audio resources
are available before registration. Prefab loading stays with the world that
owns the project's prefab data.

```cpp
void RegisterSystems(flecs::world& world) {
    if (world.has<slop::AudioModule::Resources>())
        world.import<slop::AudioModule>();
    if (world.has<PieceAnimationModule::Resources>())
        world.import<PieceAnimationModule>();
}
```

For a separate presentation world, install its resources and call
`game.RegisterSystems(world)` once if supplied. Simulation worlds can keep
their own pipelines by skipping this call.

The optional game window settings default to the project name, 1280 × 720
and resizing enabled. The editor keeps its own window settings. For a
packaged game, copy the manifest and its asset directory together and
disable hot reload. Shared engine shaders live beside the executable in
`shaders/`. Project shaders take precedence.

Use the path below `assets` without its last extension as the asset key.
For example, `knight/idle.slop` and `pawn/idle.slop` have distinct keys
`knight/idle` and `pawn/idle`. Files of the same type with the same key,
such as `ui/icon.jpg` and `ui/icon.png`, cause a project load error.

`LoadProject` recursively indexes the asset directory. The editor lists
discovered scenes under **Assets → Scenes**. It opens the optional
`startup_scene` after registering components and prefabs. Without that
setting it opens an empty scene. Prefab overrides still use the files
registered by the game through `PrefabSource`.

```cpp
assets.Preload(project, types);
const auto& menu = assets.GetScene("scenes/menu");
const auto& jump = assets.GetAnimationClip("animations/jump");
const auto& dust = assets.GetParticle("particles/dust");
const auto& knight = assets.GetSprite("pieces/knight");

// After importing AudioModule
auto& audio = world.get_mut<slop::AudioSystem>();
audio.Preload(project);
const auto* click = audio.GetClip("sounds/ui/click");
```

Preloading decodes PNG and JPEG files as sRGB textures without mipmaps
and caches a full-image sprite for each one. `App` submits pending uploads
before drawing. A custom loop should call `assets.UploadPending()` before
the first draw. The audio system preloads WAV files separately.

Getters only read memory. Missing assets throw, except for `GetClip`, which
returns null for missing sounds or unavailable audio devices. Development
hot reload updates cached animations and particles in place. Restart to
include newly added files. Direct file loaders and serialized references
still use filenames with extensions.

### Reflected scene components

Select an entity and use + Add Component to edit PointLight, DirectionalLight,
SpotLight, FlyCameraController, Control, Button, Draggable or UIImage.
The editor saves their registered properties. The preview does not run
lighting, camera controls or UI systems. UIImage currently stores only Color.

In a project's `RegisterComponents` function, mark a default-constructible
component or tag with `slop::SceneData` from `engine/serialization/scene_data.h`.
Register only the fields that should survive a save.

```cpp
world.component<game::Health>()
    .member(&game::Health::Current, "Current")
    .member(&game::Health::Max, "Max")
    .add<slop::SceneData>();
world.component<game::Knight>().add<slop::SceneData>();
```

Open the project before its scenes. Select an entity and use **+ Add Component**.
Scene files use the Flecs path for game types and preserve the original short
keys for built-in types. Tags are empty objects.

```yaml
game::Knight: {}
game::Health:
  Current: 12
  Max: 16
```

The Inspector and scene serializer use the same reflected fields. Supported
types are `int`, `float`, `bool`, reflected `std::string` and GLM float vectors of length 2–4. Omitted
fields keep their C++ defaults on a new component. Runtime pointers, callbacks
and derived state should stay out of the reflected data. Transform, Sprite2D,
Camera2D and ParticleEmitter2D retain their specialized controls and formats.

### Code-first prefabs

A project can supply `GameModule::RegisterPrefabs`
to create Flecs prefabs with C++ defaults. Attach `slop::PrefabSource` to each
prefab to specify its menu name and asset-relative override path.

Open **Prefabs** and select a prefab. The Inspector reads the editor world's
prefab after applying any saved overrides. **File → Save** writes only differences
from the C++ defaults. For example, changing only the maximum health leaves
the starting health at its C++ default.

```yaml
version: 1
type: prefab
name: Knight
components:
  kinghunt::Health:
    Max: 24
```

Use `{}` to add an optional tag and `null` to remove an optional component.
For 2D prefabs, set `Sprite2D` with a project asset path, size and tint. Drag
an image from Assets onto **TexturePath**. An optional `SpriteEffect2D` links
an animation clip and a particle asset. **Play effect** and scene **Preview**
preview scale and vertical movement once by default. Enable **Loop** to repeat
the clip while the particle burst still plays once. Use **Stop effect** to
end a looping prefab preview. Clear either effect path to disable it.
Movement and effects generated by gameplay code run only in the game.

Named Flecs prefab children appear in **Hierarchy**. Select a node to edit
its fields. Use **Reset** to restore a C++ default. The project defines the
tree with `child_of` and can use `flecs::OrderedChildren` to set drawing order.
An effect under a sprite animates that sprite. Child overrides use paths
relative to the root, so different nodes can own the same component type.

```yaml
version: 1
type: prefab
name: Knight
components: {}
children:
  Body:
    Sprite2D:
      Size: [28, 28]
  Body/Effects:
    SpriteEffect2D:
      ParticlePath: ''
  HealthBar:
    Offset2D:
      Position: [0, 14]
```

At game startup, call `slop::RegisterPrefabComponents` before reflecting types,
then call `slop::LoadPrefabOverrides` after registering the defaults
and before creating instances. Restart the game to pick up saved changes.

### Scene prefab instances

Open a project and use **Hierarchy → + Prefab** to place an instance at
the center of the 2D view. Drag it into position or edit its Transform.
Select its root or a child to edit component values. **Reset** restores the
value from the prefab loaded with this scene. Use **Restart FX** to preview
the effects together.

Each scene entity stores its transform and a `prefab` object with a registered
name, component differences and optional child differences. When opening
a scene, the editor applies C++ defaults, then the project's saved prefab,
then the instance differences. Reopen the scene to pick up saved prefab
changes. Scene edits never write back to the prefab.

### Instantiate a scene at runtime

For a scene with built-in components, load the definition once and instantiate
it in a Flecs world. Use the entity ID from the file for lookups.

```cpp
auto scene = assets.LoadScene("scenes/example.slop");
auto instance = scene.Instantiate(world);
auto root = instance.Find("root");
```

For project-specific components, register the game's types and prefabs
in the target world before reading the file. Pass their reflected fields
to the loader so it can parse game-specific overrides.

```cpp
world.import<slop::TransformModule>();
slop::RegisterPrefabComponents(world);
slop::RegisterSceneComponents(world);
const auto module = CreateGameModule();
module.RegisterComponents(world);
if (module.RegisterPrefabs)
    module.RegisterPrefabs(world);

const auto types = slop::ReflectSceneComponents(world);
for (auto prefab : slop::RegisteredPrefabs(world))
    slop::LoadPrefabOverrides(prefab, project.Assets, types);
assets.Preload(project, types);

// Later, when entering a game state
auto instance = assets.GetScene("scenes/knights").Instantiate(world);
auto knight = instance.Find("right");
```

Instantiation reads only the cached scene and the prefabs in the target world.
The world owns the entities. Each call creates independent instances, and
discarding the result keeps them alive. Keep handles within the world's
lifetime. The editor uses the same instantiation code for opening scenes and
placing prefabs. Rendering and gameplay systems remain the application's
responsibility.

### Editor shortcuts and layout

Use File > Open, Save or Save As to enter a path. Relative paths use the
working directory. The shortcuts are Ctrl+O, Ctrl+S and Ctrl+Shift+S
(Command on macOS). An asterisk marks unsaved edits. Drag the timeline to
pause and scrub. Preview supports up to 100,000 particles per burst.

Drag panel tabs to rearrange the workspace. The editor stores its docking
layout in the SDL preferences directory. Window > Reset layout restores the
default arrangement. F3 toggles Performance. The graph shows the last 120
frame times. The draw counters cover the previous preview frame and exclude
the editor UI, including the isometric guides.

Dear ImGui is linked only into the editor. Configure with
`-DSLOP_BUILD_EDITOR=OFF` to build without the editor dependency.

## Using a local checkout

A game in a sibling directory can build Slop from source. After defining its own
CMake project, the game can link the engine and copy its sprite shader with
the following setup.

```cmake
set(slop_path "${CMAKE_CURRENT_SOURCE_DIR}/../slop" CACHE PATH "Local Slop Engine source directory")
add_subdirectory("${slop_path}" "${CMAKE_CURRENT_BINARY_DIR}/slop" EXCLUDE_FROM_ALL)
add_executable(my_game main.cpp)
slop_configure_game(my_game sprite.slang)
```

Pass `-Dslop_path=/path/to/slop` when configuring to use a different checkout.
The examples are available only when building Slop directly.

## Property animation example

Three characters share one [jump clip](examples/animation/main.cpp) at 0.5×, 1× and 1.5× speed.
The clip moves, rotates, scales and recolors each body while its shadow shrinks and fades.
Left-click to pause or resume all three players.

```sh
cmake --build build --target animation_example
./build/examples/animation/animation_example
```

### Animation timeline

Open the six-track jump example in the editor from the repository root.

```sh
./build/editor/editor examples/animation/jump.slop
```

Play, pause, stop or loop the clip. Drag empty space to pause and scrub.
Select a track to see its sampled values and curves in Inspector.

Clips with events show a purple **Events** row. Click a flag or select an
event in Hierarchy to pause at that time without firing the events. Inspector
shows all events at the same timestamp in file order, including their targets
and data. Event markers are read-only. Select a property track to return to
keyframe editing.

The sprite preview runs the clip in a separate ECS world. Drag a PNG or
JPEG from Assets onto the preview, or drop a file from your desktop into
the editor with the animation tab active. The image replaces the main
placeholder sprite and keeps its aspect ratio. Save to remember the image
in `editor.preview_sprite`, relative to the clip. Save As recalculates the
path. **Reset image** restores the placeholder and clears the link on save.
A missing image leaves the clip editable. Runtime playback ignores this field.

The preview supports `Transform` and `SpriteRenderer.Color` tracks.
Clips with both `Body` and `Shadow` children use the jump example's
placeholder character. Scroll over the preview to zoom and middle-drag
to pan. Clips with other components still open for timeline editing.

- In Hierarchy, choose **Add track**, select the root or an existing child,
  then pick a reflected property. The first key uses the preview value at
  the playhead. Pick a whole vector or individual channels. A track cannot
  write to a channel already in use. Rotation uses the whole quaternion.
- **Remove** asks before deleting the selected track and its keys. Keep
  at least one track per clip.
- Click a diamond to edit its value. Drag it horizontally to retime it,
  or enter a time in Seconds and press Enter. Keys cannot cross neighbors.
- Mode and Easing control the segment from this key to the next one.
- Between keys, **Add key here** inserts the current sampled value.
  On a key, **Append key** extends the track by 0.1 seconds.
- **Delete key** leaves at least one key per track. Use File > Save As
  to keep the original clip intact.

## Animation clip files

Save a property animation as a version 1 `animation_clip` asset. Keep the loaded
clip alive while an animation library or player references it.

```cpp
#include "engine/serialization/animation_serializer.h"

slop::AnimationClip jump({
    slop::AnimationTrack<glm::vec3>("Body/Transform.Position", {
        {0.0, {0, 0, 0}, slop::Interpolation::LINEAR, slop::Easing::OUT_QUAD},
        {0.4, {0, 2, 0}, slop::Interpolation::LINEAR, slop::Easing::IN_QUAD},
        {0.8, {0, 0, 0}},
    }),
});
slop::SaveAnimationClip("jump.slop", jump);
auto loaded = slop::LoadAnimationClip("jump.slop");
```

Each entry in `data.tracks` has a property `path`, a `type` and an ordered
`keys` array. Supported types are `float`, `vec2`, `vec3`, `vec4` and `quat`.
Quaternion components use `[x, y, z, w]` order. Each key stores `time` in seconds,
`value`, `interpolation` and `easing`. The last two fields default to `linear` and control the segment
to the next key. The latest key or event determines the duration.
The library supplies the clip name and the player controls speed and looping.

### Animation events

Add an optional `events` list alongside `tracks` under `data`. This clip controls
an existing `AudioSource` on the player's child named `Speaker`.

```yaml
version: 1
type: animation_clip
data:
  tracks:
    - type: float
      path: Transform.Position.y
      keys: [{time: 0, value: 0}, {time: 1, value: 2}]
  events:
    - {time: 0, event: PlayAudio, target: Speaker}
    - {time: 0.3, event: PauseAudio, target: Speaker}
    - {time: 0.6, event: PlayAudio, target: Speaker}
    - {time: 1, event: StopAudio, target: Speaker}
```

Import `AnimationModule` and `AudioModule` in the same world. Omit `target` for
the player entity or use a relative path like `Body/Speaker`. During playback
the animation system emits each crossed event in time order, including each
loop's time-zero events. Ties follow file order. The audio system applies the
last request per source in each frame. Seeking and standalone `Advance()`
do not emit events.

For one-shot effects, use `PlayAudioCue` with the asset path relative to the
project asset directory. A target entity can emit this event without an
`AudioSource`. Each marker requests its own voice from the one-shot pool.

```yaml
# Under data, alongside tracks
events:
  - {time: 0.3, event: PlayAudioCue, data: {Cue: audio/landing}}
```

Call `assets.Preload(project)` and `audio.Preload(project)` before playback.
`App` provides the asset manager to its world. For a separate world, call
`world.emplace<slop::AudioModule::Resources>(assets)` and keep the manager
alive for the lifetime of that world. Game code can also trigger the event
directly with `entity.emit<slop::PlayAudioCue>({"audio/landing"})`.

### Custom animation events

Register the event type and its fields in each playback world before the first
frame. Put this registration in the game module's `RegisterComponents` to
share it with the editor. Register gameplay observers in the running game.

```cpp
struct CameraShake {
    float Strength = 1.f;
    float Duration = .2f;
};

world.component<CameraShake>()
    .member(&CameraShake::Strength, "Strength")
    .member(&CameraShake::Duration, "Duration")
    .add<slop::AnimationEventTag>();

actor.observe<CameraShake>([](const CameraShake& shake) {
    // Use shake.Strength and shake.Duration here.
});
```

```yaml
# Under data, alongside tracks
events:
  - time: 0.6
    event: CameraShake
    data: {Strength: 5, Duration: 0.3}
```

The player resolves tagged event types and converts scalar fields when it
binds the clip in a world. Omitted fields keep their C++ defaults. Use a
qualified name such as `game::CameraShake` if two registered types share a
short name. Treat payloads as read-only and copy any data needed later.
Unregistered events and unknown fields fail at binding. Legacy
`PlayAudioCue` markers with a top-level `cue` still load.

### Emitting particles from an animation

Use an existing `ParticleEmitter2D` and `Transform` on the player or a named
child. This marker emits one burst from the child named `Dust`.

```yaml
# Under data, alongside tracks
events:
  - {time: 0.6, event: EmitParticles, target: Dust}
```

Register the canvas before importing the particle module. Keep the canvas
alive for the lifetime of the world and begin it each frame before animation.

```cpp
world.emplace<slop::ParticleModule::Resources>(canvas);
world.import<slop::ParticleModule>();
world.import<slop::AnimationModule>();
```

Game code can also call `dust.emit<slop::EmitParticles>()`. Each request emits
one cycle, even for a looping preview. After transforms update, the module
uses the emitter's accumulated XY translation as logical canvas coordinates
from the top left, with Y increasing down. Existing bursts stay at their
original location when the emitter moves. Markers crossed in the same frame
use the same current pose.

## Particle asset files

A version 1 `particle2d` asset is a UTF-8 YAML document with a `.slop`
extension. Use the same typed definition in tools and games.

```cpp
#include "engine/serialization/particle_serializer.h"

slop::ParticleDefinition2D firework{.Name = "Firework"};
slop::SaveParticle2D("firework.slop", firework);
auto edited = slop::LoadParticle2D("firework.slop");
edited.Count = 200;
slop::SaveParticle2D("firework.slop", edited);
```

Paths are relative to the working directory unless absolute. The serializer
reads and writes the circle emitter parameters shown in the
[round-trip test](tests/serialization_tests.cpp). Invalid data and file I/O
failures throw `std::runtime_error`. Loading returns a definition without
starting playback. Call `particles.Emit(edited, origin, start)` on a
`ParticleSystem2D` to emit one cycle. The caller controls looping. Custom C++
samplers remain runtime-only.

### Particle and animation hot reload

Pass your source asset directory to the asset manager during development.
Keep the returned reference so edits are visible on subsequent frames.

```cpp
slop::AssetManager assets(device, source_directory);
const auto& dust = assets.LoadParticle("particles/dust.slop");
const auto& jump = assets.LoadAnimationClip("animations/jump.slop");
slop::AnimationLibrary library;
library.AddClip("jump", jump);
```

`App` checks loaded particle and animation files every 0.25 seconds before gameplay.
A custom loop can call `assets.PollChanges(delta_seconds)` before updating.
If a save is incomplete or the file disappears, the last valid definition
stays active. On initial load, the manager falls back to the copy beside
the executable. Omit the source directory to use packaged assets only.

Keep the asset manager alive while libraries or players use its clips.
Clip references survive reloads, but references to individual tracks and
keys expire. Players rebind tracks on the next animation update, so edited
property paths must still resolve on the target entity. Paused players stay
paused and clamp their playhead to the new duration.

## 2D particle example

The [Cosmic Particle Playground](examples/particles/main.cpp) uses timed
particle bursts and HDR bloom. Move the mouse to leave a trail of stardust.

| Input | Effect |
| --- | --- |
| Left-click | Burst at the cursor with a random or selected pattern |
| Hold left for at least 0.32 seconds and release | Charge and release a supernova |
| Hold right and move | Pull nearby sparks into a vortex |
| Release right | Scatter sparks outward |
| Space | Trigger a meteor shower |
| 1–6 | Select Cascade, Galaxy, Heart, Willow, Sakura or DNA. Press the same key again for random patterns. |

```sh
cmake --build build --target particles_example
./build/examples/particles/particles_example
```

## UI example

The standalone [stack playground](examples/ui/main.cpp) uses only a canvas.
Switch between horizontal and vertical layout, adjust spacing and padding,
and watch the three controls report their sizes in logical canvas units.
Reset restores the initial layout.

```sh
cmake -S . -B build
cmake --build build --target ui_example
./build/examples/ui/ui_example
```

With Visual Studio, run `build\examples\ui\Debug\ui_example.exe` after a Debug build.
The example bundles [Nunito under the SIL Open Font License](examples/ui/fonts/ofl.txt).
CMake copies the font, license and sprite shader beside the executable.

## 2D sprite batch

```sh
cmake --build build --target example_2d
./build/examples/2d/example_2d
```

On macOS, the example uses Dawn Metal for the HDR scene, bloom passes and
canvas overlay.

The example in `examples/2d/main.cpp` displays Kenney's
[Tiny Dungeon](https://kenney-assets.itch.io/tiny-dungeon) on the left
and three animated chests above a track on the right. The [packed PNG](https://github.com/giobi/sgravoquest-assets/blob/main/tilesets/tiny-dungeon.png)
is distributed under [CC0](https://creativecommons.org/publicdomain/zero/1.0/).

The 192×176 image contains 12 columns and 11 rows of 16×16 cells.
`GetSprite(column, row)` counts from (0, 0) at the top left.

```cpp
const auto& atlas = assets.LoadSprite("textures/tiny_dungeon.png");
const slop::SpriteSheet sheet(*atlas.Texture, 12, 11);
const auto& wizard = sheet.GetSprite(0, 7);
const auto& slime = sheet.GetSprite(0, 9);
const auto& chest = sheet.GetSprite(5, 7);
const slop::Sprite tracks(*atlas.Texture, {144, 80, 48, 48});
assets.UploadPending();

auto& renderer = tile.ensure<slop::SpriteRenderer>();
renderer.Sprite = &wizard;
renderer.PixelsPerUnit = 16.0f; // Default for 16-pixel tiles
```

The tracks span three columns and three rows starting at cell (9, 5).
The pixel rectangle `{X, Y, Width, Height}` selects all nine cells as one
sprite. X increases to the right and Y increases downward. A rectangle
must fit inside the texture and have positive dimensions. For a regular
grid, the column and row counts must divide the image dimensions evenly.

`LoadSprite` caches the full image and shares its texture with `LoadTexture`.
The sheet owns the individual cells. Keep the manager, sheet and custom
sprites alive while renderers use them. All five sprites share one texture
slot and one upload.

`SpriteRenderer` divides the sprite's pixel dimensions by `PixelsPerUnit`
to get its local size. At 16 pixels per unit, the 16×16 wizard is 1×1
and the 48×48 tracks are 3×3. The full 192×176 sheet is 12×11.
`Transform.Scale` then scales each entity independently. Camera zoom
controls how many screen pixels a world unit covers.

Set `renderer.Size` to override the local dimensions, or call
`renderer.Size.reset()` to resume automatic sizing. A null sprite draws
a solid 1×1 quad by default. The shader multiplies the sampled color by
`Color` in linear space.

`SpriteRenderer::Pivot` selects the point placed at `Transform.Position`.
Scale and rotation act around that point. Local Y increases upward, so
(0, 0) is the bottom left, (0.5, 0.5) is the default center and (1, 1)
is the top right. Pixel rectangles and UVs still start at the top left.

```cpp
renderer.Pivot = {0.5f, 0.0f}; // Keep the bottom center fixed as the sprite grows.
```

`RenderSystem` sorts world sprites by `SpriteRenderer::Sorting`, which defaults
to zero. Higher values draw later. Ties keep ECS traversal order, which can
change when entities are removed.

```cpp
renderer.Sorting = 1; // Draw above sprites with the default value of 0.
```

When building a `RenderScene` by hand, call `scene.SortSprites()` after
changing its sprite list or sort keys. Canvas commands keep their call order.

One draw can use up to 16 distinct textures. Each vertex carries a slot number
alongside its UVs. A sprite with no `Texture` uses the built-in white
texture, which also counts as one slot. Repeated textures reuse their slot.

For example, after textures A through P fill all 16 slots, another A
still fits. Texture Q starts a new draw in the same vertex buffer.
Keeping the original order preserves the appearance of overlapping sprites.

The 2D pipeline uses straight alpha. Supply unpremultiplied PNGs and set
`Color.a` to control opacity. The shader multiplies texture alpha by
`Color.a`. The GPU then blends each sprite over the previous result in
`RenderScene::SpriteItems` order, including across batch boundaries.
On an sRGB swapchain this happens in linear space. The fallback SDR
swapchain blends encoded colors, so overlaps can appear darker.

`RenderSystem` collects the sprites into `RenderScene::SpriteItems`.
`SpriteBatch::Init()` reserves space for 10,000 quads and uploads a shared
16-bit index buffer once. Each quad repeats the pattern `0 1 2 2 3 0` with
a base of four more vertices. The example draws the five scene sprites with
`DrawIndexed(30)`. A second pass draws the four-frame strip and its
highlight with `DrawIndexed(48)` when idle. The outline follows the middle chest.
Hover adds one tinted quad. Click the strip to pause or resume that chest.
Drag the strip to reposition it. Press Escape while dragging to undo the move.

Each vertex buffer holds up to 10,000 sprites. All copies are recorded
before the render pass. A frame with 25,000 sprites sharing one texture
uploads 10,000, 10,000 and 5,000 quads in one copy
pass, then issues three draws. The renderer keeps the buffers for reuse
until it is destroyed.

## Canvas2D

Include `engine/renderer/canvas_2d.h` and ship `sprite.slang` with the
application. Create the canvas once and call `Begin` each frame
to clear its draw list and fit the logical resolution into the drawable.
Positions start at the top left, with positive Y pointing down.

```cpp
slop::Canvas2D canvas({428, 340});

// Each frame after polling events and updating input
canvas.Begin(window.GetDrawableSize());
canvas.FillRect({16, 16}, {160, 48}, {0.08f, 0.09f, 0.12f, 1});
canvas.DrawRect({16, 16}, {160, 48}, {1, 1, 1, 0.5f}, 2);
canvas.DrawSprite(wizard, {24, 24}, {32, 32});
canvas.DrawLine({64, 40}, {160, 40}, {0, 1, 0, 1}, 4);
renderer.Render(rendering.GetScene(), camera, canvas);
```

One call draws the world first, then loads the same color target and
blends the canvas over it without depth testing. The canvas uses its
own camera. Empty canvases skip the extra pass. Scene pipelines must store
their final color attachment for the overlay.

`Renderer` initializes one `SpritePass` at construction. `RenderPipeline2D`
and `CanvasRenderer` share it across pipeline changes. Ship `sprite.slang`
even for 3D-only applications.

To draw only the canvas with `RenderPipeline2D`, use
`renderer.Render(canvas.GetScene(), canvas.GetCamera())`.

Sprites and rectangles use the top-left position and size. Outlines
extend inward. Lines run between two endpoints. The canvas submits
quads to the existing sprite batch in call order and borrows textures
through rendering. No entities are required.

With mouse focus, use `canvas.ToCanvas(input.GetMousePosition())` for
hit testing. It returns an empty optional in the margins or when the
drawable has zero size. Drawing outside the logical area is not clipped
to its edges.

### Control layout

A world sprite needs both `SpriteRenderer` and `Transform`. Without a transform
the render system skips it. For screen-space sprites, use a `Control` to
calculate a rectangle and a `UIImage` to draw a sprite in it.

```cpp
#include "engine/components/control.h"
#include "engine/components/ui_image.h"
#include "engine/ecs/pipeline.h"
#include "engine/modules/modules.h"

// The canvas must outlive both UI systems.
slop::Canvas2D canvas({1280, 720});
flecs::world world;
world.emplace<slop::UIResources>(canvas);
world.import<slop::UIModule>();
auto icon = world.entity();
icon.emplace<slop::Control>(slop::Control{
    .AnchorMin = {1, 0},
    .AnchorMax = {1, 0},
    .OffsetMin = {-80, 16},
    .OffsetMax = {-16, 80},
});
icon.emplace<slop::UIImage>(&sprite);

// Each frame
canvas.Begin(window.GetDrawableSize());
slop::RunFrame(world, delta_time);
renderer.Render(scene, camera, canvas);
```

The icon is 64 × 64 logical units with a 16-unit margin at the top right.
Each corner is the parent position plus its size times the anchor, plus the
offset. Anchors run from (0, 0) at the top left to (1, 1) at the bottom right.
Matching anchors keep a fixed size. The default corners stretch to fill the
nearest ancestor control or the logical canvas. Resizing the window scales
the canvas and preserves its logical dimensions. Layout alone draws nothing.

`UIRenderSystem` appends images to the canvas after layout. The sprite
must stay alive while the component uses it. Set `UIImage::Color` to tint
the sprite, or leave `Sprite` null to draw a solid rectangle. Images without
a `Control` are skipped. Parents draw before their children, and sibling
subtrees draw in attachment order. Use a common root when order matters.
Manual canvas commands after `slop::RunFrame(world, delta_time)` draw on top.

### Stack layout

Add `StackLayout` from `engine/components/stack_layout.h` to a control.
The existing `UILayoutSystem` arranges its direct child controls in attachment
order. The default direction is vertical.

```cpp
auto menu = world.entity();
menu.add<slop::Control>();
auto& stack = menu.ensure<slop::StackLayout>();
stack.Direction = slop::LayoutDirection::VERTICAL;
stack.Padding = 16;
stack.Spacing = 8;

for (int i = 0; i < 3; ++i) {
    auto row = slop::AddChild(menu);
    row.add<slop::Control>();
    row.add<slop::UIImage>();
}
```

The first pass measures unwrapped label text, sprite pixel sizes and nested
stacks from children to parents. The second pass assigns rectangles from
parents to children. Padding applies to all four edges. Spacing goes between
items. Children fill the cross axis and share any extra space equally along
the stack axis. When short on space, the stack shrinks their lengths in
proportion to their desired sizes. Text wraps at draw time without reflowing
the stack.

In a scene, give the parent both `Control` and `StackLayout`. Choose
`VERTICAL` or `HORIZONTAL` in the Inspector. Give each button a child
`Control` and a `Rectangle2D`. The camera converts the rectangle's local size
to logical canvas pixels for measurement. Set `Control.MarginBefore` to add
space before one child. This margin shrinks with the child when space is tight.
The 2D editor previews these bounds without saving them into the transform.

A stack overrides its direct child controls' anchors and offsets without
changing the stored values. Detaching a child restores its anchored layout.
Children without a control consume no space. See the horizontal preview
strip in `examples/2d/main.cpp`.

### Buttons

Include `engine/components/button.h` and `engine/modules/modules.h`.
The UI module runs input after layout and before drawing. The canvas and
input must outlive the world.

```cpp
world.emplace<slop::UIResources>(canvas, &input);
world.import<slop::UIModule>();

auto play = world.entity();
play.emplace<slop::Control>(slop::Control{
    .AnchorMax = {0, 0}, .OffsetMin = {16, 16}, .OffsetMax = {176, 64}});
play.add<slop::UIImage>();
play.ensure<slop::Button>().OnClick([] { StartGame(); });

// Each frame after polling window events
input.Update();
canvas.Begin(window.GetDrawableSize());
slop::RunFrame(world, delta_time);
```

A button uses its control rectangle. Images and labels without a
`Button` or `Draggable` let clicks through. The last interactive control in
paint order wins, including disabled
buttons, which block clicks without activating. Use a common parent to set
sibling priority. `Hovered` tracks the current hit. `Pressed`, `Released`
and `Clicked` last one update. `Down` stays on the original button during a drag.
Releasing over that same button fires `OnClick` once. Losing mouse focus or
disabling the button cancels the press. Registering another handler replaces
the old one. Pass `{}` to clear it.

### Dragging a control

Add `slop::Draggable` from `engine/components/draggable.h` to a `Control`.
The same `UIInputSystem` handles both clicks and drags. A left-button press
starts a drag once either axis moves by `Threshold` (default 3 canvas units).
Once dragging starts, releasing cannot trigger `Button::OnClick`.

- `OnDragStart` fires once when the pointer reaches the threshold.
- `OnDrag` reports movement while held, even outside the original control.
- `OnDragEnd` reports the final release position inside the canvas.
- `OnDragCancel` fires on Escape, leaving the canvas, losing mouse focus,
  enabling mouse capture, or disabling the associated button during a drag.

Each handler receives a `const slop::DragEvent&` with the press position
`Start`, current `Position`, and movement since the previous update `Delta`,
all in canvas units. Use `Position - Start` for the full displacement.
The application decides what moves and which drops are valid. See
`examples/2d/main.cpp` for a strip that restores its offsets on cancellation.

### UI labels

With the same layout and render systems, add a `Label` from
`engine/components/label.h` to an entity with a `Control`.

```cpp
auto caption = world.entity();
caption.emplace<slop::Control>(slop::Control{
    .AnchorMax = {0, 0},
    .OffsetMin = {16, 16},
    .OffsetMax = {216, 96},
});
auto& label = caption.ensure<slop::Label>();
label.Font = &assets.LoadFont("fonts/Nunito-650.ttf", 24);
label.Text = "Select a training level";
label.Align = slop::TextAlign::CENTER;
label.Wrap = true;

// Each frame, upload any glyphs first requested during the UI update.
canvas.Begin(window.GetDrawableSize());
slop::RunFrame(world, delta_time);
assets.UploadPending();
renderer.Render(scene, camera, canvas);
```

`UIRenderSystem` draws the label above the same entity's `UIImage`.
It snaps the text anchor to drawable pixels and aligns each line within
the control. Text starts at the top. `Wrap` defaults to false. Enabling it
uses the control width without clipping vertically or resizing the control.
Change `Text`, `Color` or `Scale` before the update. Empty labels, missing
fonts and zero-size rectangles produce no text.

### Canvas text

Place a trusted TTF file beside the executable under `fonts/`. Each path and
pixel height has its own glyph cache. Prewarm known characters during setup
to avoid rasterizing them on their first visible frame.

```cpp
auto& font = assets.LoadFont("fonts/Nunito-650.ttf", 24);
font.Prewarm("0123456789");
assets.UploadPending();

// Each frame
canvas.Begin(window.GetDrawableSize());
canvas.DrawText(font, "Score 120", {16, 16});
assets.UploadPending();
renderer.Render(scene, camera, canvas);
```

`DrawText` reads UTF-8 and positions the top of the first line at the given
canvas coordinates. A visible glyph adds one sprite. Spaces advance the pen
and a newline starts another line. Shaping and kerning are still pending.

Use `font.MeasureText("Score 120", scale)` with the same scale as `DrawText`
(default 1). The returned `glm::vec2` gives the longest line's advance,
including trailing spaces, and the total line height in canvas units.
A final newline adds a blank line. Empty text returns zero size.
These are layout dimensions and can differ from visible ink bounds.
Measurement reads font metrics without rasterizing or uploading glyphs.

The `align` argument of `DrawText` anchors each line independently at the given X.
Choose `TextAlign::LEFT` (default), `CENTER` or `RIGHT`. Y remains the top of
the first line. Alignment uses the scaled advance, including trailing spaces.

```cpp
canvas.DrawText(font, "Paused", {214, 16}, glm::vec4{1.0f}, 1.0f, slop::TextAlign::CENTER);
```

To wrap text, pass the same positive `max_width` in canvas units to both
calls. Zero (the default) keeps only explicit line breaks.

```cpp
constexpr float max_width = 160.0f;
const auto size = font.MeasureText("Select a training level", 1.0f, max_width);
canvas.DrawText(font, "Select a training level", {214, 16}, glm::vec4{1.0f},
                1.0f, slop::TextAlign::CENTER, max_width);
```

Wrapping skips separator spaces at a break and allows breaks between CJK
characters. Long words split at UTF-8 code point boundaries. A single glyph
wider than the limit occupies its own line. This basic layout does not
implement full Unicode line breaking or grapheme clustering.

For mixed text, register fallback fonts before prewarming. Both `Prewarm`
and `DrawText` check the primary face first, then the explicitly added faces
in order. If none contains the character, the primary missing glyph is used.

```cpp
auto& labels = assets.LoadFont("fonts/GameSansTC.ttf", 33);
labels.AddFallback(assets.LoadFont("fonts/Nunito-650.ttf", 36));
labels.Prewarm("座標 0123456789,");
canvas.DrawText(labels, "座標 5, 5", {16, 16});
assets.UploadPending();
```

The primary font sets the baseline and line height. Each fallback keeps its
own pixel size and atlas. Fallbacks are borrowed from the same device and
must remain alive while in use. The list belongs to the cached font, so all
users of the same path and pixel height share it.

New glyphs fill 1024 × 1024 RGBA8 pages. Full pages keep their original UVs.
After preparing the canvas, call `UploadPending()` before rendering. It uploads
each modified page in full once and skips GPU submission if nothing changed.

## Sprite animation

The three chests share a `SpriteAnimationLibrary` with two clips, `open`
and `close`. Each animator starts the other clip when one finishes.
From left to right they play at 0.5×, 1× and 2×. Only the second frame
of `open` logs a message. The second frame of `close` has no handler.

For a single chest that opens once, import the render and animation modules.
Animation runs before render extraction, so a new sprite appears in the same update.
Each frame pairs a sprite with a positive duration in seconds.

```cpp
const slop::SpriteAnimationClip open_chest({
    {sheet.GetSprite(5, 7), 1.0},
    {sheet.GetSprite(6, 7), 0.15},
    {sheet.GetSprite(7, 7), 0.25},
    {sheet.GetSprite(8, 7), 0.6},
});

slop::SpriteAnimationLibrary animations;
animations.AddClip("open", open_chest);

flecs::world world;
world.import<slop::RenderModule>();
world.import<slop::AnimationModule>();
auto chest = world.entity();
chest.add<slop::Transform>();
chest.add<slop::SpriteRenderer>();
auto& animator = chest.emplace<slop::SpriteAnimator>(animations).get_mut<slop::SpriteAnimator>();
animator.OnFrame("open", 1, [] { slop::log::Info("Chest entered its second frame"); });
animator.OnComplete("open", [] { slop::log::Info("Chest animation finished"); });
animator.Play("open");
```

The sheet owns the sprites. The library borrows the clips, and each
animator borrows the library. Keep all three alive while animators use
them. Clip names must be nonempty and unique within a library. Pass
`true` as the clip constructor's second argument to loop.

- Before the first `Play`, the animator leaves the renderer's sprite alone.
- `Play("open")` starts at frame 0, preserving playback speed. Switching
  clips interrupts the previous one without firing its completion handler.
  The new sprite and frame 0 callback take effect on the next animation update.
- `Pause()` and `Resume()` preserve progress. `SetSpeed(2.0f)` doubles the rate.
- `Stop()` resets to frame 0 without firing completion. Natural completion
  holds the last frame and calls `OnComplete` once. Loops never complete.
- `OnFrame` uses zero-based indices. Registering again replaces that handler.
  Handlers belong to a single animator and clip name. Each frame entry queues one notification, even when one update crosses
  several frames. Handlers run in order after the animation system finishes
  visiting entities. They observe the resulting playback position, and
  changing playback does not cancel already queued notifications.

## World and entities

Slop uses Flecs worlds and entities directly. Creating a world or entity
requires no window, GPU or physics simulation. Entities start empty.

```cpp
#include <flecs.h>

struct Health {
    int Current = 100;
};

void Example() {
    flecs::world world;
    auto player = world.entity();
    player.add<Health>();
    player.get_mut<Health>().Current -= 10;
    player.remove<Health>();
    player.destruct();
}
```

An entity handle can be copied. Destroying the entity invalidates all copies.
Use `is_alive()` while the world is alive and `has<T>()` before
accessing optional components. Adding or removing components, creating entities,
or changing the hierarchy can move component storage. Keep entity handles across
these operations and look up component references again before use. Never
use a handle after its world is destroyed.

### Entity hierarchy

Include `engine/ecs/hierarchy.h` for the hierarchy helpers. Slop stores parent links
with Flecs `ChildOf` and preserves attachment order with `OrderedChildren`.
Grouping entities can have children without a transform.

```cpp
flecs::world world;
auto menu = world.entity();
auto button = slop::AddChild(menu);
auto label = slop::AddChild(button);

auto panel = world.entity();
slop::SetParent(button, panel); // The label stays attached to the button.
slop::RemoveParent(button);   // The button is now a root.
```

`button.parent()` returns a null entity for a root. `slop::GetChildren(menu)`
returns a snapshot of direct children in attachment order. Setting the same parent twice preserves sibling order.
`SetParent()` returns false for invalid handles, links across worlds, and
cycles, leaving the previous relationship intact.

`slop::DestroyEntity(world, button)` destroys only the button. Its direct children
become roots and keep their local transforms and descendants. Use native
`button.destruct()` to delete the whole subtree.

### Transform hierarchy

Import `TransformModule` for a standalone transform pass. `RenderModule`
already imports it. The pipeline updates transforms after gameplay and animation.
The system walks the hierarchy from the roots each frame, passing through
grouping entities that lack a transform. Both sprites and meshes use
the resulting world matrices.

```cpp
flecs::world world;
world.import<slop::TransformModule>();
auto player = world.entity();
player.ensure<slop::Transform>().Position = {10, 0, 0};
auto weapon = world.entity();
weapon.ensure<slop::Transform>().Position = {2, 0, 0};

slop::SetParent(weapon, player); // KEEP_LOCAL by default
slop::RunFrame(world, 0.0f);       // Local X = 2, world X = 12
slop::RemoveParent(weapon);    // Local X = 2, now at the root
slop::SetParent(weapon, player, slop::ParentMode::KEEP_WORLD);
slop::RunFrame(world, 0.0f);       // Local X = -8, world X = 2
```

`Position`, `Rotation`, `Scale` and `GetMatrix()` describe local space.
Read `WorldMatrix` after the transform system runs. Its value is the
parent world matrix times the local matrix.

`KEEP_WORLD` computes the new local transform from the current local values,
even before the next update. It also works with `RemoveParent()`. Check the
return value. The operation fails without changing the hierarchy if the
moving entity lacks a transform, the new parent matrix is singular, or the
required local matrix has a collapsed axis or shear.

### Modules and execution order

Include `engine/ecs/pipeline.h` and `engine/modules/modules.h`. Slop modules
import `CoreModule`, which defines the phases of the Flecs pipeline. Import
only the features the world uses. A headless world can run gameplay and
transforms without creating a window or GPU device.

```cpp
flecs::world world;
auto& rendering = world.import<slop::RenderModule>().get_mut<slop::RenderModule>().Rendering;
world.emplace<slop::UIResources>(canvas, &input);
world.import<slop::UIModule>();
world.import<slop::AnimationModule>();
world.emplace<slop::LocalizationResources>(localization);
world.import<slop::LocalizationModule>();
```

Each module installs once per world. The first import binds borrowed resources
such as the canvas, input and localization catalog. Keep them alive until the
world is destroyed. Set up each resource once before importing its module.
Omit the input pointer in `UIResources` to run layout and drawing alone.

`slop::RunFrame(world, seconds)` runs the pipeline with the supplied time step, including
zero. Flecs orders the phases by their dependencies regardless of import order.

```text
BeginFrame → CameraControl → Gameplay → Localization → Animation → Physics2D → Physics3D → Transform
           → UILayout → UIInput → Audio → RenderExtract → UIRender → Overlay
```

Import `Physics2DModule` to simulate boxes in [the physics example](examples/physics_2d/).
One world unit represents one meter. Each world accumulates frame time and steps Box2D
at 60 Hz with four substeps. It accepts up to 0.25 seconds per frame to limit catch-up.

| Body type | Who controls position and rotation? |
| --- | --- |
| `STATIC` | The transform places walls and floors directly. |
| `KINEMATIC` | Gameplay or animation sets a target pose. Box2D moves toward it over the frame’s fixed steps, so a platform can carry other bodies. |
| `DYNAMIC` | Box2D writes local XY and Z rotation back before world matrices are computed. |

Set the starting pose before adding a dynamic body. To animate a character without
moving its collider, put the sprite on a child and animate the child’s transform.
Use `set<Transform>()` or `modified<Transform>()` to notify the collider of scale changes.

A body can have both a `BoxCollider2D` and a `CircleCollider2D`. The circle uses
the larger absolute axis scale when the transform is stretched. An optional
`PhysicsMaterial2D` applies to both shapes. Friction defaults to 0.6 and cannot
be negative. Restitution defaults to zero and is clamped to the range [0, 1].

In the example, the left ramp is slippery and the right ramp has more grip.
The pink ball has zero restitution and the lime ball has 0.9. Hold A/D to push
the pink ball, press Space to jump, S to zero its velocity, or R to reset.

Include `engine/components/rigid_body_2d.h` for these world-space controls.
They act on dynamic bodies. Both force and impulse act at the center of mass.

```cpp
ball.set<slop::Force2D>({{5, 0}});          // Apply 5 N on every fixed step.
ball.remove<slop::Force2D>();               // Stop applying force.
ball.emit<slop::ApplyImpulse2D>({{0, 4}});  // Add 4 N·s once.
ball.set<slop::LinearVelocity2D>({{2, 0}}); // Replace velocity in m/s.
```

The optional `LinearVelocity2D` component reports velocity after physics. Use
`set` or `modified` to send a new velocity to the body. Emit impulses after
the body and collider exist. Gravity and collisions still affect the next step.

The pink ball turns pale when it touches the floor and returns to pink when it
leaves. Observe contacts on either entity and use `Other` to identify its partner.

```cpp
ball.observe<slop::CollisionEnter2D>([floor](const slop::CollisionEnter2D& hit) {
    if (hit.Other == floor)
        slop::log::Info("Landed");
});
```

Both entities receive `CollisionEnter2D` and `CollisionExit2D` per solid collider
pair during the fixed step, before transform writeback. Continued contact emits
no additional events. Triggers are excluded. Destroying a collider skips the
exit notification for that pair.

Set `IsTrigger` on a box or circle to detect overlaps without blocking movement.
Both entities receive `TriggerEnter2D` and `TriggerExit2D` once per collider pair,
even if both shapes are triggers. As with solid collisions, removing a collider
during overlap skips the exit event.

```cpp
zone.set<slop::BoxCollider2D>({.Size = {2, 1}, .IsTrigger = true});
zone.observe<slop::TriggerEnter2D>([ball](const slop::TriggerEnter2D& hit) {
    if (hit.Other == ball)
        slop::log::Info("Ball entered the zone");
});
```

#### Collision filtering

Each box and circle has its own 64-bit `Filter`. `Category` identifies the collider
(default bit 0). `Mask` selects the categories it accepts (default all bits).
Both masks must accept the other collider for a collision or trigger overlap.
A zero mask excludes everything.

In the physics example, only the pink ball belongs to the player category.
The blue ring turns gold while that ball overlaps it. Other objects pass
through without sending trigger events.

```cpp
constexpr std::uint64_t player = 1ULL << 1;
ball.set<slop::CircleCollider2D>({.Radius = .46f, .Filter = {.Category = player}});
ring.set<slop::CircleCollider2D>(
    {.Radius = .7f, .IsTrigger = true, .Filter = {.Mask = player}});
```

Combine categories with `|`. To update a filter in place, edit the collider
with `get_mut` and call `modified` so Box2D receives the change.

```cpp
constexpr std::uint64_t enemy = 1ULL << 2;
ring.get_mut<slop::CircleCollider2D>().Filter.Mask = player | enemy;
ring.modified<slop::CircleCollider2D>();
```

#### 2D raycasts

Include `engine/physics/raycast_2d.h`. Pass two world-space points to query
the segment between them. In the example, a yellow line extends up to five
meters below the pink ball and stops at the first solid surface.

```cpp
constexpr std::uint64_t solid = 1ULL;
const auto to = from + glm::vec2{0, -5};
if (auto hit = slop::Raycast2D(world, from, to, {.Category = player, .Mask = solid})) {
    line.To = hit->Point;
}
```

The closest hit contains the Flecs `Entity`, world-space `Point`, surface
`Normal` and `Distance` in meters from the start. The ray skips shapes already
overlapping its start. Triggers participate when both filters allow them.
The example assigns the ring a separate category to exclude it from the ray.

A miss, a zero-length segment or a world without `Physics2DModule` returns
`std::nullopt`. Queries read the current Box2D state. Run after the physics
phase to see the results of this frame's simulation.

#### 2D shape casts

In the physics example, press **1** for a ray, **2** for a circle or **3** for
an axis-aligned box. The gold outline shows where the center stops along the
five-meter path. The query moves no physics bodies.

Use the same header, filter and optional hit type as `Raycast2D`.
Both endpoints describe the center in world space. Supply a radius for a
circle or the full width and height for a box.

```cpp
const auto circle = slop::CircleCast2D(world, from, to, .35f, {.Mask = solid});
const auto box = slop::BoxCast2D(world, from, to, {1.2f, .4f}, {.Mask = solid});
```

`Point` lies on the contacted surface. `Distance` measures how far the center
travels before contact. For a circle of radius 0.35 m starting 2 m above a
flat floor, the center travels about 1.65 m. Box2D allows a small contact
tolerance. Zero-distance hits are ignored, including starting overlaps.
Nonpositive or nonfinite dimensions return `std::nullopt`.

#### 2D overlap queries

Hold **Q** in the physics example for a circle or **E** for a rectangle.
Cyan borders highlight dynamic crates overlapping the area around the pink
ball. Release the key to clear the highlight.

Include `engine/physics/overlap_2d.h` to query a fixed area in world space.
The circle takes a radius. The axis-aligned box takes full width and height.

```cpp
const auto nearby = slop::OverlapCircle2D(world, center, 3.f, {.Mask = solid});
const auto inside = slop::OverlapBox2D(world, center, {7.f, 4.f});
```

Both return a snapshot of matching Flecs entities. Partial overlap counts.
An entity with multiple matching colliders appears once. Triggers and the
entity at the center can be included if both collision filters allow it.
No matches, invalid dimensions or a missing physics world yield an empty
vector. Queries do not move bodies or emit contact events.

#### 2D physics debug drawing

Press **F6** in the physics example to toggle the overlay. Box2D supplies
the outlines of boxes and circles, including trigger shapes. The trigger
ring has a pale gold outline. Red dots mark contact points and cyan lines
show their normals. The yellow ground ray belongs to the example and stays
visible with the overlay off.

Include `engine/physics/physics_debug_draw_2d.h` and toggle the world tag
in a world with `Physics2DModule` and `RenderModule`.

```cpp
world.add<slop::PhysicsDebugDraw2D>();    // Show diagnostics.
world.remove<slop::PhysicsDebugDraw2D>(); // Hide them.
```

The render system appends the outlines to the world scene after sorting
sprites. These lines and circles live for one frame and use world units.

### 3D physics world

Import `Physics3DModule` to create a Jolt physics world. Each Flecs world has
its own gravity, initially (0, -9.81, 0) in meters per second squared.
The 2D and 3D modules can be imported independently or together.

```cpp
#include "engine/modules/modules.h"
#include "engine/physics/physics_world_3d.h"

flecs::world world;
world.import<slop::Physics3DModule>();
world.get_mut<slop::PhysicsWorld3D>().SetGravity({0, -1.62f, 0});
```

Open `examples/physics_3d/playground.slop` in the editor to inspect the
starting poses, lights, rigid bodies and colliders. In the 3D camera view,
**Play** starts Jolt in a separate world using the current scene, including
unsaved edits. Select a crate in Hierarchy to see its live local position and
rotation. **Pause** freezes the simulation, **Resume** continues it, and
**Stop** discards the simulation while preserving edits and undo history.

In edit mode, click a visible model to select it or click the background
to clear selection. GPU picking uses the nearest visible mesh surface and
works without physics colliders. Models inside a prefab select its scene
root. Use Hierarchy for entities without a visible mesh.

Drag the gizmo handles to edit the selection. **W** moves along world axes,
**R** rotates around local axes and **S** scales along local axes. Each drag
is one transform undo step. Play and Pause disable these editing controls.

During Play, the first visible Camera3D can use a FlyCameraController.
Focus the Workspace and keep the cursor over the image. Use WASD to fly,
Q/E to descend or ascend, and hold the right mouse button to look around.
Release the button or press Esc to free the cursor. R resets the camera
only. Stop discards camera movement along with the physics simulation.

Toggle **Colliders** in the 3D camera toolbar to overlay wireframes, including
edges behind meshes. Blue marks static bodies, green dynamic bodies, orange
kinematic bodies and pink triggers. The edit view uses the authored collider
and its transform. Play and Pause show the live Jolt shape, including
its offset. The overlay is local to the editor tab and is never saved.

For the moving lift and ball throws, open the built project and press Play.

```sh
cmake --build build --target editor physics_3d_example -j8
./build/editor/editor build/examples/physics_3d/physics_3d.slop
```

Both hosts use the same playground systems. Left-click to throw and press R
to reset the entire playground. The project loads the copy of the scene in
the build directory. Rebuilding refreshes it from the source file, so make
lasting edits in `examples/physics_3d/playground.slop`. Opening that scene
directly runs the built-in camera and physics systems only.

The [3D physics example](examples/physics_3d/) uses four unit-sized glTF
models. Transform scale sets the visual size and collider dimensions.
Ten dynamic crates settle on a static deck. A kinematic lift carries two
more crates through contact alone, with no parent relationship. Press R to
recreate the moving bodies and reset the camera. Use WASD to fly, Q/E to
descend or ascend, and hold the right mouse button to look around.
Left-click to throw a ball from the camera toward the cursor. With the right
button held, aim through the center of the screen. Gravity bends the flight
path. Reset clears all balls. The example keeps at most 32 and removes
those falling below y = -15 m.

#### 3D rigid bodies and colliders

Include `engine/components/transform.h`, `engine/components/rigid_body_3d.h`
and one collider header from `engine/components/` such as `box_collider_3d.h`,
`sphere_collider_3d.h` or `capsule_collider_3d.h`. Each body needs exactly
one collider. Adding more suspends the body until only one remains.
Add the components in any order.

```cpp
auto crate = world.entity()
    .set<slop::Transform>({.Position = {0, 5, 0}})
    .set<slop::RigidBody3D>({.Type = slop::BodyType::DYNAMIC, .Mass = 2.f})
    .set<slop::BoxCollider3D>({.Size = {1, 2, 1}});
```

A sphere uses the largest absolute scale axis for its radius. For fast
projectiles enable continuous collision detection and emit a world-space
impulse in N·s after creating the body. This launches a 1.5 kg sphere at
32 m/s along negative Z.

```cpp
auto ball = world.entity()
    .add<slop::Transform>()
    .set<slop::RigidBody3D>({.Type = slop::BodyType::DYNAMIC, .Mass = 1.5f, .Continuous = true})
    .set<slop::SphereCollider3D>({.Radius = .27f});
ball.emit<slop::ApplyImpulse3D>({{0, 0, -48}});
```

A capsule extends along local Y. Rotate the transform to change its axis.
`CylinderHeight` measures the straight section between the cap centers.
At unit scale, total height is `CylinderHeight + 2 * Radius`. Both dimensions
must be positive. The radius uses the larger absolute X or Z scale, and
the cylinder length uses the absolute Y scale.

For a 1.8-unit capsule with its origin at the feet, use the following
component on the rigid body.

```yaml
CapsuleCollider3D:
  Radius: 0.3
  CylinderHeight: 1.2
  Offset: [0, 0.9, 0]
```

The default body is static. Both physics modules use the same `BodyType`
values (`STATIC`, `KINEMATIC`, `DYNAMIC`). Dynamic mass is in kilograms.
Box size is full local width, height and depth. The local offset and size
follow the world scale. A nonpositive dimension, invalid dynamic mass or
a transform with shear or zero scale disables the body until corrected.

Set the starting pose before the first frame. Use `set` or call `modified`
after editing scale, rigid body settings or collider settings. These changes
rebuild the Jolt body and reset velocity. `IsTrigger` creates a sensor.

#### 3D character controller

`CharacterController3D` uses Jolt's `CharacterVirtual` at the world's fixed
physics rate. Put it on a root entity with a `Transform` at the feet and
no `RigidBody3D`. The upright capsule uses world units independent of mesh
scale. Height includes both caps and must exceed twice the radius.

```cpp
#include "engine/components/character_controller_3d.h"

auto player = world.entity().add<slop::Transform>()
    .set<slop::CharacterController3D>({.Radius = .35f, .Height = 1.8f});
player.get_mut<slop::CharacterController3D>().DesiredVelocity = {2.f, 0.f};
```

Set the requested world X/Z velocity in metres per second during gameplay.
Zero stops horizontal input. On a jump press, set `JumpSpeed` once to a positive
upward speed in metres per second. The next physics step consumes the request
and applies it only on the ground. Physics handles gravity, floor contact and
sliding against rigid bodies, then writes the foot position and `Grounded`.
Changing position teleports the controller. This virtual capsule has no
inner rigid body, so rays and other virtual characters do not see it.

#### 3D joints

Include `engine/components/joint_3d.h`. Add one `Joint3D` to a body to
connect it to another body in the same world. At least one must be dynamic.
For example, with two aligned unit boxes stacked vertically, hinge the
bottom of the upper box to the top of the lower box.

```cpp
upper.set<slop::Joint3D>({
    .Connected = lower.id(),
    .Type = slop::JointType3D::HINGE,
    .ConnectedFrame = {.Anchor = {0, .5f, 0}},
    .LocalFrame = {.Anchor = {0, -.5f, 0}},
    .MinAngle = -.5f, .MaxAngle = .5f,
});
```

Anchors are relative to each entity origin before scale. Rotate each frame
to choose its local X hinge or twist axis. The frames coincide at zero
rotation. `FIXED` locks both frames. `HINGE` and `SWING_TWIST` use angles in
radians with limits spanning zero. `SWING_TWIST` also takes a circular
`SwingHalfAngle`. Use collider filters to exclude overlapping neighbours.

The physics phase creates the constraint once both bodies exist and reconnects
it after either body is rebuilt. Use `upper.remove<slop::Joint3D>()` to detach.

Add `JointMotor3D` to the hinge or swing-twist entity to drive it toward
the desired rotation relative to the connected body. Use `set` to change
the target and `remove<JointMotor3D>()` to go passive while keeping limits.
For a free-moving body such as a ragdoll pelvis, use `WORLD_ORIENTATION`
without a connected entity. Its motor applies torque toward a world rotation
and leaves all three translation axes free.

```cpp
pelvis.set<slop::Joint3D>({.Type = slop::JointType3D::WORLD_ORIENTATION});
pelvis.set<slop::JointMotor3D>({.Stiffness = 2400, .Damping = 500, .MaxTorque = 780});
```

#### Collision events

```cpp
ball.observe<slop::CollisionEnter3D>([floor](const slop::CollisionEnter3D& hit) {
    if (hit.Other == floor) {
        // The ball made contact with the floor.
    }
});
```

Both solid bodies receive `CollisionEnter3D` and `CollisionExit3D` after
dynamic transforms have been synchronized. Each event carries the other
entity in `Other`. A persistent contact emits no additional events.
These events follow Jolt's active contacts, so sleeping can end a contact
and waking can start it again. Pairs with a destroyed or replaced body
are skipped.

#### Trigger events

Set `IsTrigger` on a collider to detect overlaps without blocking motion.

```cpp
zone.set<slop::BoxCollider3D>({.IsTrigger = true});
zone.observe<slop::TriggerEnter3D>([](const slop::TriggerEnter3D& hit) {
    // hit.Other entered the zone.
});
```

When either collider is a trigger, both entities receive `TriggerEnter3D`
and `TriggerExit3D` in place of collision events. Two triggers also report
each overlap once per side. The same Jolt contact lifetime rules apply.

#### 3D collision filtering

All 3D colliders have a 64-bit `Filter`. Set `Category` to the bits
the collider belongs to (default 1) and `Mask` to the categories it accepts
(default all bits). Both masks must accept the other collider. A zero mask
disables contacts and trigger events.

For example, a player in category 2 can enter a zone in category 4. The
zone ignores objects in the default category.

```cpp
player.set<slop::SphereCollider3D>({.Filter = {.Category = 2, .Mask = 4}});
zone.set<slop::BoxCollider3D>({.IsTrigger = true, .Filter = {.Category = 4, .Mask = 2}});
```

The same zone in a scene file looks like this.

```yaml
BoxCollider3D:
  IsTrigger: true
  Filter: {Category: 4, Mask: 2}
```

Combine categories with `|` in C++. Changing the filter with `set` or
`modified` rebuilds the collider's body and resets its velocity.

#### 3D raycasts

Include `engine/physics/raycast_3d.h`. Pass two world-space endpoints.
For a unit-length camera direction, this checks the first 100 world units.

```cpp
const auto to = origin + direction * 100.f;
if (auto hit = slop::Raycast3D(world, origin, to)) {
    auto target = hit->Entity;
    auto point = hit->Point;
    auto normal = hit->Normal;
    float distance = hit->Distance;
}
```

The nearest matching collider wins, including triggers. The point and
surface normal are in world space. Distance is measured from the start.
Pass an optional fourth argument such as `{.Mask = 2}` to filter the ray
using the same two-way category rules as collisions.

Shapes containing the start are skipped. A miss, a zero-length segment
or a world without `Physics3DModule` returns `std::nullopt`.

#### 3D shape casts

Use `SphereCast3D` or `BoxCast3D` from the same header when the moving
object has width. The endpoints describe the center's path. The sphere
takes a radius and the axis-aligned box takes full width, height and depth.

```cpp
auto sphere = slop::SphereCast3D(world, from, to, .5f);
auto box = slop::BoxCast3D(world, from, to, {1, 1, 2}, {.Mask = 1});
```

Both return the closest `RaycastHit3D` using the same filtering and trigger
rules as a ray. Initial overlaps are skipped. Nonpositive dimensions and
zero-length paths return `std::nullopt`.

`Distance` measures how far the center moved. `Point` lies on the target.
For example, a sphere of radius 0.5 moving straight toward a wall 5 units
from its center makes contact after traveling 4.5 units.

#### 3D overlap queries

Include `engine/physics/overlap_3d.h` to find all entities touching a volume
at its current position. A collider can overlap even when its center lies
outside the volume.

```cpp
auto nearby = slop::OverlapSphere3D(world, center, 5.f);
auto targets = slop::OverlapBox3D(world, center, {4, 2, 6}, {.Mask = 2});
```

Use a world-space center and a positive radius or full axis-aligned box
dimensions. Both queries include triggers and apply the same two-way
category filtering as raycasts. Each matching entity appears once, in
entity ID order. Invalid dimensions, a missing physics module or no hits
produce an empty vector.

#### Friction and bounce

Add an optional `PhysicsMaterial3D` to the same entity as the rigid body
and its collider. In the editor, stop Play and select `deck` to edit
the surface in the Inspector. The playground uses low friction on the deck
and a bouncy material on thrown balls.

```yaml
PhysicsMaterial3D: {Friction: 0.05, Restitution: 0}
```

```cpp
#include "engine/components/physics_material_3d.h"

ball.set<slop::PhysicsMaterial3D>({.Friction = .4f, .Restitution = .65f});
```

Friction resists sliding. Jolt combines the two friction coefficients using
their geometric mean, so zero on either surface removes contact friction.
Restitution controls rebound speed along the contact normal. Jolt uses the
larger coefficient of the two surfaces. Slop clamps friction to zero or
higher and restitution to [0, 1] when applying them to Jolt.

Use `set` or call `modified<slop::PhysicsMaterial3D>()` after mutating the
component. Changes preserve the body's velocity. Removing it restores
the defaults of 0.2 friction and zero restitution.

#### 3D simulation and transform ownership

`RunFrame(world, delta_seconds)` runs the physics phase after animation and
before transform propagation. Each world steps Jolt at 60 Hz on the calling
thread. It accepts up to 0.25 seconds per frame and carries fractional time
forward. A frame at 30 FPS normally runs two steps. At 120 FPS, two frames
supply enough time for one step.

| Body type | Position and rotation during simulation |
| --- | --- |
| `STATIC` | The current world transform places the body directly. |
| `KINEMATIC` | Gameplay or animation supplies the target. Jolt computes velocity over the steps due this frame so the body can carry dynamic objects. |
| `DYNAMIC` | Jolt drives the body. The engine converts its world pose back to local position and rotation before computing world matrices. |

Animate a child entity to move the visual independently of a dynamic body.
For parented bodies, keep the parent scale uniform to avoid shear.

### Desktop main loop

Include `engine/app/app.h` and `engine/modules/modules.h`. An `App` owns a
`GameRuntime` and borrows the SDL window, SDL input, asset manager and renderer.
Create those resources and any borrowed animation libraries before the app.

```cpp
slop::App app(window, input, assets, renderer);
auto& world = app.GetWorld();
auto& rendering = world.import<slop::RenderModule>().get_mut<slop::RenderModule>().Rendering;
auto camera = world.entity();
camera.ensure<slop::Transform>().Position.z = 3;
camera.add<slop::Camera>();
camera.add<slop::ActiveCamera>();
return app.Run({.Scene = rendering.GetScene()});
```

`Run()` polls events and exits on close before starting another frame.
It measures elapsed seconds and optionally clamps them to `MaxDeltaTime`.
The app polls asset changes and updates SDL input. The runtime sets the
3D viewport size when present and begins the optional canvas before
running the ECS pipeline. Register client systems on `phase::BeginFrame` to use
the updated input before camera control and gameplay. Systems in the same
phase run in registration order. Use `phase::Overlay` to draw above the UI.
After `RunFrame()` returns successfully, `App` uploads pending assets and glyphs
and renders the scene. A canvas supplied as the main scene is drawn once.
See `examples/2d/main.cpp` for a separate overlay and `examples/ui/main.cpp`
for a canvas-only scene.

Keep the scene, camera, canvas and system captures alive throughout
`Run()`. The loop retains the examples' 16 ms delay after each frame.
Standalone worlds can still call `slop::RunFrame(world, seconds)` without SDL or a GPU.

### Running one game frame

A host with its own event loop can use `engine/app/game_runtime.h` directly.
The runtime owns one Flecs world, imports `CoreModule`, binds the borrowed
input and audio assets, then calls the optional `RegisterComponents`,
`RegisterSystems` and `OnStart` callbacks in order. Keep the input and assets alive
until the runtime is destroyed.

```cpp
slop::GameRuntime runtime(input, assets, game);
auto& world = runtime.GetWorld();

// Once per frame, after the host updates input:
runtime.RunFrame(delta_seconds, drawable_size, &canvas);
```

Omit the canvas argument for a 3D-only scene. The host handles window
events, timing, asset polling and render submission.

### Camera and frame resources

`App` binds its input device to the world. Read `world.get<slop::InputState>().Device`
and use `it.delta_time()` for seconds inside a system. A standalone world can
borrow a test input with `world.emplace<slop::InputState>(input)`.

`RenderModule` extracts the active camera into `RenderScene::View`. Put the
projection on `Camera` and the pose on `Transform`. Add `ActiveCamera` to one
camera entity at a time. The renderer reads the world position and rotation
after hierarchy propagation. To switch views, move `ActiveCamera` to another
camera. Multiple active cameras in one scene raise a fatal error. An explicit
`RunConfig::View` overrides the scene camera, as in the canvas-only example.

For interactive flight, include `engine/components/fly_camera_controller.h`
and add the following before calling `Run()` with a root camera.

```cpp
world.import<slop::CameraModule>();
camera.ensure<slop::FlyCameraController>().EnableLightPreview = true;

auto flashlight = slop::AddChild(camera);
flashlight.add<slop::Transform>();
flashlight.ensure<slop::SpotLight>().Intensity = 2.0f;
```

R restores the camera's first local pose. With light preview enabled, L
releases mouse capture and freezes flight while the forward pipeline uses
the sun's view. The flashlight remains attached to the free camera.

### Update components with a system

Include `engine/components/transform.h` for `slop::Transform`. A single component
selects every entity with it. Listing more components narrows the selection
to entities with all of them.

```cpp
struct Velocity {
    glm::vec3 Value{0.0f};
};

struct MovementModule {
    explicit MovementModule(flecs::world& ecs) {
        ecs.system<slop::Transform, const Velocity>()
            .kind<slop::phase::Gameplay>()
            .each([](flecs::iter& it, size_t, slop::Transform& transform,
                     const Velocity& velocity) {
                transform.Position += velocity.Value * it.delta_time();
            });
    }
};

void MoveExample() {
    flecs::world world;
    world.import<slop::CoreModule>();
    world.import<MovementModule>();

    auto player = world.entity();
    player.add<slop::Transform>();
    player.ensure<Velocity>().Value = {2.0f, 0.0f, 0.0f};
    slop::RunFrame(world, 0.5f); // The player moves one unit along +X.
}
```

The Flecs pipeline runs systems by phase, then by registration order within
each phase. Gameplay runs before Transform and render extraction. Use
`.with<Tag>()` on the system builder to filter by an empty tag.

For a task that runs once per frame, use a system with no query terms.

```cpp
world.system<>().kind<slop::phase::Gameplay>().run([](flecs::iter& it) {
    UpdateGame(it.delta_time());
});
```

Systems registered during `slop::RunFrame` begin on the next frame.
Use `world.query_builder<T>().each(...)` to visit matching entities.

### Render a world

`engine/ecs/` contains the Flecs-facing API and system lifecycle.
The engine's components live in `engine/components/`, including `Transform`,
`MeshRenderer` and the light types. Concrete systems such as `RenderSystem`
live in `engine/systems/`. Models, materials and GPU upload code remain in
`engine/renderer/`.

```cpp
slop::AssetManager assets(*device);
const auto& model = assets.LoadModel("models/shader_ball.glb");
assets.UploadPending();

slop::Renderer renderer(*device, *swapchain, assets);

flecs::world world;
auto& rendering = world.import<slop::RenderModule>().get_mut<slop::RenderModule>().Rendering;
auto ball = world.entity();
ball.add<slop::Transform>();
ball.emplace<slop::MeshRenderer>(model);

// Once per frame
slop::RunFrame(world, delta_time);
renderer.Render(rendering.GetScene(), camera);
```

Each update gathers entities with both components,
skipping zero scale, plus point lights, spotlights and up to one
directional light. Both passes read the same render items until the next
update. Without a directional light the shadow map stays clear.

The sandbox owns the window, device, swapchain, assets and app. The app owns the world.
The device must outlive the asset manager. Keep the manager alive for the
lifetime of the renderer and all references to its models and shaders.
`GetScene()` returns a reference to the `RenderScene` rebuilt on each update.
You can also build a scene directly without a world. Each item borrows its model.

### Replace the render pipeline

`Renderer` calls `Init` once when it takes ownership of a pipeline. The default
`ForwardRenderPipeline` creates the shadow and main pipelines for both
back-face culling and two-sided drawing, creates the shadow map and samplers,
and uploads a white fallback pixel. The window-sized depth texture is created
on the first visible frame and replaced when the size changes.
Pass `true` as the third argument to `Render` for the light camera preview,
or use `renderer.Render(scene, camera, canvas, true)` with an overlay.

To start with 2D, pass the pipeline directly to the constructor. This skips
all 3D initialization.

```cpp
#include "engine/renderer/render_pipeline_2d.h"
#include "engine/renderer/renderer.h"

slop::Renderer renderer(*device, *swapchain, assets,
                        std::make_unique<slop::RenderPipeline2D>());
```

A custom pipeline can choose its own passes. This example clears the window
to green and accepts an empty scene.

```cpp
#include "engine/renderer/renderer.h"
#include "engine/renderer/render_scene.h"

class ClearPipeline final : public slop::RenderPipeline {
public:
    void Init(slop::RenderContext&) override {}

    void Render(slop::RenderContext&, slop::RenderFrame& frame, const slop::RenderScene&,
                const slop::Camera&) override {
        slop::ColorAttachment color{.Texture = frame.ColorTarget};
        color.ClearColor = {0.0f, 1.0f, 0.0f, 1.0f};
        auto pass = frame.Commands.BeginRenderPass(color);
    }
};

// In the application, before rendering a frame
renderer.SetPipeline(std::make_unique<ClearPipeline>());
renderer.Render({}, camera);
```

Call `SetPipeline` between frames. The renderer keeps the current pipeline
until the new one finishes initialization. `RenderContext` provides the
device, swapchain and assets. `RenderFrame` provides the command buffer,
size, light preview flag, final color target and shared sprite pass. End every
pass before returning. The host that created the command buffer submits it.
To switch back, include `engine/renderer/forward_render_pipeline.h` and call
`renderer.SetPipeline(std::make_unique<slop::ForwardRenderPipeline>())`.

### Render into a viewport texture

Choose the output format when creating a renderer. A window renderer uses
`Render` and manages swapchain acquisition and submission. A texture renderer
uses `RenderTo` and records into a command buffer supplied by the host.

```cpp
constexpr auto format = slop::TextureFormat::RGBA8_SRGB;
slop::RenderContext viewport{*device, *swapchain, assets, format};
slop::Renderer renderer(viewport, std::make_unique<slop::RenderPipeline2D>());
auto target = device->CreateTexture({
    1280, 720, format,
    slop::TextureUsageFlags::COLOR_TARGET | slop::TextureUsageFlags::SAMPLED,
});

auto commands = device->CreateCommandBuffer();
renderer.RenderTo(*commands, *target, scene, camera, &canvas);
// The host can now sample the viewport in another pass.
commands->Submit();
```

Omit the last argument for a scene without an overlay. Resizing only requires
a new target of the same format. The renderer uses the texture's dimensions.
`RenderTo` leaves the swapchain untouched. Read the command buffer's stats
for this path. `GetLastFrameStats` tracks window submissions only.

In a custom pipeline, use `context.OutputFormat` to build the final pipeline,
`context.NeedsSRGBEncoding()` for manual output encoding and
`frame.ColorTarget` as the final attachment. The target is null for a window.
For `PostProcess2D`, use `Output::FINAL` for the last effect and
`Output::TEXTURE` for intermediate passes.

## Import a static model

The sandbox loads both models through `slop::AssetManager`. CMake copies
`shader_ball.glb`, `ground.glb` and the earlier `assembly.glb` example
beside the executable under `models/`.

```cpp
slop::AssetManager assets(*device);
const auto& model = assets.LoadModel("models/shader_ball.glb");
const auto& ground = assets.LoadModel("models/ground.glb");
assets.UploadPending();
```

`LoadModel()` resolves relative paths from the executable directory and caches
each model by its lexically normalized path. Repeated loads return the same
reference, even before upload. Call `UploadPending()` after loading a group of
models and before drawing them. It skips submission when nothing is pending.

In Blender, select the objects and their parents, then export the selection as glTF 2.0 with normals and UVs enabled and compression off.
For separate glTF files, keep external buffers and images at the relative paths
specified in the JSON. Use trusted local files.

`LoadGltfModel()` returns CPU-side `ModelData` with meshes, nodes and
root indices. It selects the default scene, falling back to the first
scene. Files without scenes use parentless nodes. Mesh-only files get
one identity node per mesh.

The shader ball uses five materials. Its dimpled band provides UVs and normals
but omits tangents so that loading the scene exercises MikkTSpace. Press R to
return to the initial view at (0, 0.8, 3.15), looking down 16 degrees.

## Shared geometry

Each model owns one vertex buffer and one index buffer. The importer packs
geometry directly into two contiguous arrays in `ModelData`. A `Mesh` stores
ranges into those arrays and keeps the primitive material assignments.
Indices are local to each mesh, so the 16-bit limit of 65,536 vertices
applies per mesh. The earlier `assembly.glb` illustrates instancing with a box
and two rings. Its offsets below count elements.

| Draw | Index count | First index | Base vertex | Instances |
| --- | ---: | ---: | ---: | ---: |
| Box sides | 24 | 0 | 0 | 1 |
| Box caps | 12 | 24 | 0 | 1 |
| Both rings | 2304 | 36 | 24 | 2 |

## GPU instancing

The static model groups opaque instances by mesh index once at load time.
Each instance of a mesh uses the same primitive materials. The renderer
pushes view-projection once per frame into vertex uniform slot 0. Slots 1
and 2 hold matching model and normal matrices for up to 64 instances
per batch. Each array uses up to 4 KiB. C++ and
Slang share this limit in `engine/renderer/shaders/mesh_limits.h`. A larger group
continues in another batch, with instance IDs starting at zero again.

The vertex shader uses `SV_InstanceID` to select a transform. Both rings
use the same 2,304 indices, so one indexed draw renders both positions.
The two box primitives use different colors and still need separate draws.
This grouping assumes opaque geometry and can change scene traversal order.

The importer reads POSITION, NORMAL, TEXCOORD_0 and RGB from COLOR_0.
For each primitive the shader multiplies vertex RGB, the material's
`baseColorFactor` and a `baseColorTexture` sample. The box caps use an
embedded checkerboard. The sides and both rings share one white 1×1
fallback texture. Missing vertex colors and factors default to white.

Base color and normal images can be PNG or JPEG in a buffer view or a
relative file. The importer shares images within each role. The same upload
batch carries geometry, sRGB base colors and linear RGBA8_UNORM normal
maps. The importer preserves normalTexture.scale and authored TANGENT
vectors. When a normal map needs tangents, MikkTSpace generates them from
positions, normals and TEXCOORD_0. Corners with different tangent frames
get separate vertices.

The main pass binds the normal map at fragment sampler slot 2. The vertex
shader transforms the tangent with the model matrix and flips its handedness
for mirrored instances. After interpolation, the fragment shader makes the
tangent perpendicular to the normal and reconstructs the bitangent. It
decodes RGB to [-1, 1], scales XY by `normalTexture.scale` and uses the
three axes to transform the sampled normal into world space for lighting.
Shadow bias still uses the original surface normal.

Materials without a normal map use a scale of zero and skip sampling.
The smooth cap, pedestal and ground exercise this path.

This example uses TEXCOORD_0 and one linear repeat sampler for every material.
Data URIs, custom glTF samplers, UV transforms and mipmaps are outside this lesson.

The vertex shader transforms normals with the inverse transpose of the
linear part of each instance's model-to-world matrix. The fragment shader
uses interpolated world positions and normals for Lambert diffuse and
Blinn-Phong specular lighting. The highlight peaks where the world normal
aligns with the halfway vector between the light and view directions.
Fragment slot 0 holds the camera position, one directional light and two
arrays of local lights. Edit the `PointLight` and `SpotLight` components in
`examples/sandbox/main.cpp` to change the scene. The sample starts with a blue
and an orange point light and a white spotlight. The flashlight entity
follows the camera. Hold the right mouse button and turn to sweep its
beam across the model. With a `Transform`, light positions are local offsets
and directions are rotated by `WorldRotation`, independent of scale. Without
one, light positions and directions use world space. A spotlight points down
local −Z by default. Its cutoff angles are in degrees.

Either list can be empty. Each holds up to 8 lights, as defined in
`engine/renderer/shaders/mesh_limits.h`. The renderer reports an error
if a list exceeds its limit. Each frame the CPU uploads both counts and
the fixed-size arrays together. Each fragment starts with ambient and
directional lighting, then adds the contribution of each active light.
Both types use inverse-square falloff capped at 0.1 world units and
skip exact overlap. Only spotlights apply angular falloff.

Slot 1 holds the material color and shininess per primitive.
The sample uses ambient 0.2, diffuse 0.65 and specular 0.35 with exponent 32.
Transparency, skinning,
animation, morph targets and required glTF extensions are outside this scope.

## Directional shadow map

Each visible frame begins with a depth-only pass. It renders the shader ball
and ground from the sun into a 1024 × 1024 D16 texture. The light camera
covers 10 × 10 world units regardless of the window size. Holding L uses
the window aspect ratio for the color preview only.

The shadow pipeline has zero color targets and uses an empty fragment
shader in `shadow.slang`. Depth testing keeps the closest
surface at each texel. The pass clears depth to 1 and stores the result for
the main pass. The main pass binds the shadow map at fragment sampler
slot 1, leaving slot 0 for the material's base color.

In `mesh.slang`, `SunVisibility` projects each world position using the
same light matrix as the depth pass. It flips Y when mapping to texture
coordinates. A 3×3 percentage-closer filter (PCF) compares the projected
depth with nine shadow texels and averages the visibility results.
To reduce self-shadowing, the depth bias increases from 0.0005 to 0.005
as the angle between the surface normal and the direction to the sun
approaches 90 degrees. Visibility scales only direct sunlight. Ambient,
point and spot lighting remain visible. Positions outside the map are
treated as lit. Samples at the edge clamp to the nearest border texel.

## Mesh shaders

Edit `mesh.slang` and `shadow.slang` in `engine/renderer/shaders/`.
The forward renderer and the RHI preview share base color sampling and tangent-space
normal mapping in `mesh_surface.h`. Rebuild to copy the shaders and shared headers
beside the executable, then restart the sandbox to pick up changes.

On the first request for each shader, `AssetManager` calls the Slang C++ API.
The compiler session shares the parsed module between `VertexMain` and
`FragmentMain`. Each stage is linked separately and passed directly to the
GPU device in memory. Shader errors appear in the application log at load time.

Include `engine/assets/asset_manager.h` to load a shader inside a pipeline.

```cpp
const auto& vertex_shader = context.Assets.LoadShader(
    "mesh", slop::ShaderStage::VERTEX, {.UniformBuffers = 3});
```

The asset manager selects a format supported by its device. It creates the
shader immediately, so no `UploadPending()` call is needed. Pipelines share
the cached shader when the name, stage, uniform buffer count and sampler
count match. Each pipeline still builds its own graphics state.

Slang compiles shaders to WGSL in memory for Dawn.
Keep the Slang shared library accessible to the executable along with the
shader sources. Windows builds copy the required DLLs beside the sandbox.

## Device and resource ownership

`slop::CreateDevice()` creates a Dawn device.
The device creates resources and command buffers through the public RHI
interfaces. Each factory returns a `std::unique_ptr` owned by the caller.
Keep the device alive until its resources are destroyed and the window
alive until its swapchain is destroyed. Use resources from the same device
when uploading, binding or drawing.

## Asynchronous pixel readback

Create a buffer with `BufferUsageFlags::COPY_DST | BufferUsageFlags::MAP_READ`.
One `R32_UINT` pixel takes four bytes. Record the copy after the render pass
ends and call `MapAsync()` after submission.

```cpp
{
    auto copy = commands->BeginCopyPass();
    copy->CopyTextureToBuffer(*texture, x, y, *readback);
}
commands->Submit();
readback->MapAsync();
```

`App` and the editor call `device.ProcessEvents()` once per frame. In a custom
loop, call it on the same thread before checking `readback->GetMapState()`.
Leave a `PENDING` request alone and check again next frame. Once `MAPPED`,
copy the bytes from `GetMappedRange()` before calling `Unmap()`. On `FAILED`,
call `Unmap()` to reset the buffer without reading. Only submit a new copy
into the buffer when it is `UNMAPPED`.

## Upload once, draw every frame

1. `AssetManager::UploadPending()` calls `Model::QueueUpload()` for each
   new model. One transfer buffer and copy pass carry the geometry and
   textures for both models. After submission the manager releases the
   temporary CPU data and keeps the GPU models in its cache.
2. Each frame the sandbox updates the world and collects the render items.
   The renderer acquires the swapchain image and skips drawing when minimized.
   The forward pipeline resizes the depth texture when needed.
3. The shadow pass draws opaque geometry without material bindings.
   Ending the pass preserves the depth texture.
4. The main pass binds the pipeline once and geometry buffers per model.
   The renderer pushes a batch of transforms and updates color per primitive.
   It calls `DrawIndexed(count, mesh.IndexOffset + primitive.FirstIndex,
   mesh.VertexOffset, instance_count)` for each primitive in the batch.
   A mirrored entity or glTF instance switches both passes to two-sided rendering.
5. The main pass ends before the command buffer is submitted.

## Logging

Include `engine/core/logger.h`. Each log line includes the level and the
caller's file and line. Use C++ format strings and pass runtime text as
an argument to `"{}"`. The engine privately links the compiled
`spdlog::spdlog` target with `SPDLOG_USE_STD_FORMAT` enabled.

```cpp
slop::log::Info("GPU backend: {}", device->GetDriverName());
slop::log::Warn("Ignoring invalid camera settings");
slop::log::Error("Cannot load shader: {}", path);
```

`info` writes to stdout. Other levels write to stderr. The three calls
above return normally, so the caller decides whether to skip an operation
or return an error. For failures that cannot safely continue, `log::Fatal`
logs once at the `critical` level and throws `slop::log::FatalError`. The sandbox catches it
after stack unwinding and exits with status 1. Use `error` in destructors.
