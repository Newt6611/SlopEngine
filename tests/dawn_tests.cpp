#include "test_input.h"
#include "engine/app/game_runtime.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/app/runtime_3d.h"
#include "engine/components/scene_3d.h"
#include "engine/components/mesh_renderer.h"
#include "engine/ecs/hierarchy.h"
#include "engine/assets/asset_manager.h"
#include "engine/audio/audio_system.h"
#include "engine/camera/camera.h"
#include "engine/components/animation_player.h"
#include "engine/components/audio_source.h"
#include "engine/components/transform.h"
#include "engine/core/logger.h"
#include "engine/ecs/pipeline.h"
#include "engine/modules/modules.h"
#include "engine/renderer/forward_render_pipeline.h"
#include "engine/renderer/material.h"
#include "engine/renderer/model.h"
#include "engine/renderer/post_process_2d.h"
#include "engine/renderer/render_scene.h"
#include "engine/renderer/render_pipeline_2d.h"
#include "engine/renderer/renderer.h"
#include "engine/renderer/sprite_batch.h"
#include "engine/renderer/upload_batch.h"
#include "engine/rhi/device.h"
#include "engine/serialization/animation_serializer.h"
#include "engine/serialization/particle_serializer.h"
#include "engine/serialization/slop_file.h"

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <array>
#include <cstring>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>

namespace {

bool CheckGameRuntime(slop::AssetManager& assets) {
    struct Frames {
        int Starts = 0;
        int Count = 0;
        float Seconds = 0;
    };
    const slop::GameModule game{
        .RegisterComponents = [](flecs::world& world) { world.emplace<Frames>(); },
        .RegisterPrefabs = nullptr,
        .RegisterSystems = [](flecs::world& world) {
            auto& frames = world.get_mut<Frames>();
            if (frames.Starts != 0)
                throw std::runtime_error("Game started before system registration");
            world.system<>().kind<slop::phase::Gameplay>().run([&frames](flecs::iter& it) {
                ++frames.Count;
                frames.Seconds += it.delta_time();
            });
        },
        .OnStart = [](flecs::world& world) {
            auto& frames = world.get_mut<Frames>();
            if (frames.Count != 0 || !world.has<slop::InputState>() ||
                !world.has<slop::AudioModule::Resources>())
                throw std::runtime_error("Invalid game startup order");
            ++frames.Starts;
        }};
    slop::test::TestInput input;
    slop::GameRuntime runtime(input, assets, game);
    auto& world = runtime.GetWorld();
    if (&world.get<slop::InputState>().Device != &input ||
        &world.get<slop::AudioModule::Resources>().Assets != &assets)
        return false;

    slop::Canvas2D canvas({100, 50});
    world.system<>().kind<slop::phase::BeginFrame>().run([&canvas](flecs::iter&) {
        canvas.DrawLine({0, 0}, {10, 10}, glm::vec4(1));
    });
    runtime.RunFrame(.25f, {100, 50}, &canvas);
    runtime.RunFrame(.125f, {400, 200}, &canvas);
    const auto& frames = world.get<Frames>();
    slop::GameRuntime other(input, assets, game);
    const auto& other_frames = other.GetWorld().get<Frames>();
    return frames.Starts == 1 && frames.Count == 2 && frames.Seconds == .375f &&
           other_frames.Starts == 1 && other_frames.Count == 0 &&
           canvas.GetScene().SpriteItems.size() == 1 &&
           canvas.ToCanvas({200, 100}) == glm::vec2(50, 25);
}

bool CheckRuntime3D(slop::AssetManager& assets) {
    slop::SceneDefinition scene{"Runtime", {{"hidden", "Hidden", "", {}}, {"eye", "Eye", "", {}}}};
    scene.Entities[0].Visible = false;
    scene.Entities[0].Components = {{"Camera3D", {}}, {"DirectionalLight", {}}};
    scene.Entities[1].Components = {{"Camera3D", {{"VerticalFov", 45.f}}}};
    scene.Entities[1].Local.Position = {1, 2, 3};

    struct Ready {};
    struct Started {};
    const slop::GameModule game{.RegisterComponents = nullptr,
                                .RegisterPrefabs = nullptr,
                                .RegisterSystems = [](flecs::world& world) {
                                    if (world.count<slop::ActiveCamera>() != 1 ||
                                        !world.has<slop::Viewport3D>() || world.has<Ready>())
                                        throw std::runtime_error(
                                            "Invalid 3D runtime registration order");
                                    world.add<Ready>();
                                },
                                .OnStart = [](flecs::world& world) {
                                    if (!world.has<Ready>() || world.has<Started>() ||
                                        !world.has<slop::RenderModule>())
                                        throw std::runtime_error("Invalid 3D startup order");
                                    world.add<Started>();
                                }};
    slop::test::TestInput input;
    slop::GameRuntime runtime(input, assets);
    auto& world = runtime.GetWorld();
    auto instance = slop::StartScene3D(world, scene, assets, game);
    if (!world.has<Started>() || !instance.Find("eye").has<slop::ActiveCamera>())
        return false;
    auto& viewport = world.get_mut<slop::Viewport3D>();
    const auto& rendered = world.get<slop::RenderModule>().Rendering.GetScene();
    for (const auto size : {glm::vec2{800, 600}, glm::vec2{360, 720}}) {
        runtime.RunFrame(1.f / 60, glm::ivec2(size));
        if (!rendered.View || rendered.Sun || rendered.View->GetPosition() != glm::vec3(1, 2, 3) ||
            rendered.View->GetProjectionMatrix() != viewport.Projection ||
            viewport.Projection != slop::Camera3D{.VerticalFov = 45.f}
                                       .MakeCamera(size.x / size.y)
                                       .GetProjectionMatrix())
            return false;
    }
    return true;
}

bool CheckSceneLoad(slop::Device& device) {
    namespace fs = std::filesystem;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto root = fs::temp_directory_path() / ("slop_scene_" + std::to_string(stamp));
    fs::create_directories(root / "scenes");
    slop::SceneDefinition source{"Example", {{"root", "Root", "", {}}}};
    source.Entities.front().Local.Position = {2, 3, 0};
    slop::SaveScene(root / "scenes/example.slop", source);
    fs::create_directories(root / "clips/pieces");
    fs::create_directories(root / "effects");
    slop::SaveAnimationClip(root / "clips/pieces/jump.slop",
                            slop::AnimationClip(
                                {slop::AnimationTrack<float>("Transform.Position.x", {{0, 0}, {1, 4}})},
                                {{.25, "PlayAudioCue", "", {{"Cue", "effects/hit"}}},
                                 {.5, "PlayAudioCue", "", {{"Cue", "effects/hit"}}}}));
    slop::SaveParticle2D(root / "effects/dust.slop", {.Name = "Dust", .Count = 12});
    std::ofstream(root / "effects/hit.slop")
        << "version: 1\ntype: audio_cue\nclip: effects/hit\npitch: 1.2\n";
    std::ofstream(root / "effects/notes.txt") << "Ignored";
    // A 1x1 PNG. The image is removed before the pending GPU upload.
    constexpr char pixel[] =
        "\x89PNG\r\n\x1a\n\0\0\0\rIHDR\0\0\0\1\0\0\0\1\x08\x04\0\0\0\xb5\x1c\x0c\x02"
        "\0\0\0\x0bIDAT\x78\xda\x63\x64\xf8\x0f\0\x01\x05\x01\x01\x27\x18\xe3\x66"
        "\0\0\0\0IEND\xae\x42\x60\x82";
    for (auto directory : {"ui", "pieces"}) {
        fs::create_directory(root / directory);
        std::ofstream(root / directory / "icon.png", std::ios::binary).write(pixel, sizeof(pixel) - 1);
    }
    std::ofstream(root / "game.slop") << R"(version: 1
type: project
name: Example
data:
  assets: .
  module: game
  startup_scene: scenes/example
)";
    auto project = slop::LoadProject(root / "game.slop");
    slop::AssetManager assets(device, project, false);
    if (!fs::equivalent(assets.GetBasePath(), root) || project.Textures.size() != 2)
        return false;
    // A getter must not load a file even if it exists on disk.
    try {
        (void)assets.GetParticle("effects/dust");
        return false;
    } catch (const std::runtime_error&) {
    }
    // A reference must resolve to an indexed sound before the cue enters the cache.
    try {
        assets.Preload(project);
        return false;
    } catch (const std::runtime_error& error) {
        if (!std::string_view(error.what()).contains("effects/hit"))
            return false;
    }
    // One second of silent 8 kHz mono PCM for the animation markers.
    constexpr char wav[] = "RIFF\xa4\x3e\0\0WAVEfmt \x10\0\0\0\1\0\1\0"
                           "\x40\x1f\0\0\x80\x3e\0\0\2\0\x10\0data\x80\x3e\0\0";
    std::ofstream(root / "effects/hit.wav", std::ios::binary)
        .write(wav, sizeof(wav) - 1) << std::string(16000, '\0');
    project.IndexAssets();
    auto missing = project;
    missing.AudioCues.clear();
    try {
        assets.Preload(missing);
        return false;
    } catch (const std::runtime_error& error) {
        if (!std::string_view(error.what()).contains("unknown audio cue: effects/hit"))
            return false;
    }
    assets.Preload(project);
    slop::AnimationLibrary library;
    library.AddClip("jump", assets.GetAnimationClip("clips/pieces/jump"));
    flecs::world world;
    world.emplace<slop::AudioModule::Resources>(assets);
    world.import<slop::AudioModule>();
    world.import<slop::AnimationModule>();
    world.import<slop::TransformModule>();
    auto& audio = world.get_mut<slop::AudioSystem>();
    audio.Preload(project);
    fs::remove_all(root);
    assets.UploadPending();
    const auto& cue = assets.GetAudioCue("effects/hit");
    if (cue.Clip != "effects/hit" || cue.Bus != slop::AudioBus::SFX || cue.Volume != 1.f ||
        cue.MinPitch != 1.2f || cue.MaxPitch != 1.2f || cue.Priority != 0)
        return false;
    const auto& sprite = assets.GetSprite("ui/./icon");
    if (sprite.Texture != &assets.GetTexture("ui/icon") ||
        sprite.Texture == assets.GetSprite("pieces/icon").Texture || sprite.PixelSize != glm::vec2(1))
        return false;
    if (assets.GetParticle("effects/./dust").Count != 12 ||
        assets.GetAnimationClip("clips/pieces/jump").Duration != 1)
        return false;
    const auto& scene = assets.GetScene(project.StartupScene.value());
    auto player = world.entity().add<slop::Transform>().emplace<slop::AnimationPlayer>(library);
    player.get_mut<slop::AnimationPlayer>().Play("jump");
    slop::RunFrame(world, .5f);
    if (player.has<slop::AudioSource>())
        return false;
    if (audio.IsAvailable()) {
        // Both crossed markers must occupy voices, even after the files were removed.
        if (!audio.IsPlaying() || audio.PlayOneShot(cue))
            return false;
        audio.StopOneShots();
        player.emit<slop::PlayAudioCue>({"effects/hit"});
        if (!audio.IsPlaying())
            return false;
    }
    auto instance = scene.Instantiate(world);
    slop::RunFrame(world, 0);
    auto entity = instance.Find("root");
    auto other = assets.GetScene("scenes/./example").Instantiate(world);
    return entity && other.Find("root") != entity &&
           glm::vec3(entity.get<slop::Transform>().WorldMatrix[3]) == glm::vec3(2, 3, 0);
}

bool CheckAnimationReload(slop::Device& device) {
    namespace fs = std::filesystem;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto root = fs::temp_directory_path() / ("slop_animation_" + std::to_string(stamp));
    fs::create_directories(root);
    const auto path = root / "jump.slop";
    auto modified = fs::file_time_type::clock::now();
    const auto save = [&](const char* field, double duration, float end) {
        slop::SaveAnimationClip(path,
                                slop::AnimationClip({
                                    slop::AnimationTrack<float>(field, {{0, 0}, {duration, end}}),
                                }));
        fs::last_write_time(path, modified += std::chrono::seconds(4));
    };
    save("Transform.Position.x", 1, 4);
    slop::AssetManager assets(device, root);
    const auto& clip = assets.LoadAnimationClip("jump.slop");
    slop::AnimationLibrary library;
    library.AddClip("jump", clip);
    flecs::world world;
    world.import<slop::AnimationModule>();
    world.import<slop::TransformModule>();
    auto entity = world.entity().add<slop::Transform>().emplace<slop::AnimationPlayer>(library);
    auto& player = entity.get_mut<slop::AnimationPlayer>();
    player.Play("jump", true);
    slop::RunFrame(world, .25f);
    if (entity.get<slop::Transform>().Position.x != 1)
        return false;

    // Same track count, different property. Keep the playhead and refresh the binding.
    save("Transform.Position.y", 1, 8);
    assets.PollChanges(.25f);
    slop::RunFrame(world, .25f);
    if (&assets.LoadAnimationClip("./jump.slop") != &clip || player.GetCurrentClip() != &clip ||
        player.GetTime() != .5 || entity.get<slop::Transform>().Position != glm::vec3(1, 4, 0))
        return false;

    player.Pause();
    std::ofstream(path) << "{";
    fs::last_write_time(path, modified += std::chrono::seconds(4));
    assets.PollChanges(.25f);
    if (clip.Duration != 1 || clip.GetRevision() != 1)
        return false;

    save("Transform.Position.z", .25, 7);
    assets.PollChanges(.25f);
    slop::RunFrame(world, .25f);
    fs::remove_all(root);
    return !player.IsPlaying() && player.GetTime() == .25 && clip.GetRevision() == 2 &&
           entity.get<slop::Transform>().Position == glm::vec3(1, 4, 7);
}

bool CheckParticleReload(slop::Device& device) {
    namespace fs = std::filesystem;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto root = fs::temp_directory_path() / ("slop_reload_" + std::to_string(stamp));
    fs::create_directories(root / "particles");
    const auto path = root / "particles/dust.slop";
    slop::ParticleDefinition2D dust{.Name = "Dust", .Count = 20};
    slop::SaveParticle2D(path, dust);
    slop::ProjectDefinition project;
    project.Assets = root;
    project.IndexAssets();
    slop::AssetManager assets(device, project, true);
    assets.Preload(project);
    const auto& cached = assets.GetParticle("particles/dust");
    if (cached.Count != 20 || &assets.LoadParticle("particles/./dust.slop") != &cached)
        return false;

    // Set timestamps explicitly so this also works on coarse-resolution filesystems.
    const auto initial = fs::last_write_time(path);
    dust.Count = 31;
    slop::SaveParticle2D(path, dust);
    fs::last_write_time(path, initial + std::chrono::seconds(4));
    assets.PollChanges(.25f);
    if (cached.Count != 31)
        return false;

    std::ofstream(path) << "{";
    fs::last_write_time(path, initial + std::chrono::seconds(8));
    assets.PollChanges(.25f);
    if (cached.Count != 31)
        return false;
    fs::remove(path);
    assets.PollChanges(.25f);
    if (cached.Count != 31)
        return false;

    dust.Count = 17;
    slop::SaveParticle2D(path, dust);
    fs::last_write_time(path, initial + std::chrono::seconds(8));
    assets.PollChanges(.25f);
    fs::remove_all(root);
    return cached.Count == 17 && &cached == &assets.LoadParticle("particles/dust.slop");
}

bool CheckReadback(slop::Device& device, slop::Buffer& buffer,
                   std::span<const std::byte> expected) {
    using slop::MapState;
    if (buffer.GetMapState() != MapState::UNMAPPED)
        return false;
    buffer.MapAsync();
    if (buffer.GetMapState() != MapState::PENDING)
        return false;

    // Only the test waits here. Apps process events once per frame.
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (buffer.GetMapState() == MapState::PENDING) {
        if (std::chrono::steady_clock::now() >= deadline)
            return false;
        device.ProcessEvents();
        std::this_thread::yield();
    }
    if (buffer.GetMapState() != MapState::MAPPED)
        return false;
    const auto bytes = buffer.GetMappedRange();
    const bool matches = bytes.size() == expected.size() &&
                         std::memcmp(bytes.data(), expected.data(), expected.size()) == 0;
    buffer.Unmap();
    return matches && buffer.GetMapState() == MapState::UNMAPPED;
}

bool CheckReadbackLifetime(slop::Device& device) {
    namespace flags = slop::BufferUsageFlags;
    constexpr slop::BufferDesc desc{6, flags::COPY_DST | flags::MAP_READ};
    {
        auto abandoned = device.CreateBuffer(desc);
        abandoned->MapAsync();
    }
    auto readback = device.CreateBuffer(desc);
    auto upload = device.CreateBuffer({desc.Size, flags::COPY_SRC | flags::MAP_WRITE});
    for (std::uint16_t value : {1, 2}) {
        const std::array<std::uint16_t, 3> indices{0, value, 3};
        const auto bytes = std::as_bytes(std::span(indices));
        auto mapped = upload->Map();
        std::memcpy(mapped.data(), bytes.data(), bytes.size());
        upload->Unmap();
        auto commands = device.CreateCommandBuffer();
        {
            auto pass = commands->BeginCopyPass();
            pass->CopyBufferToBuffer(*upload, *readback, desc.Size);
        }
        commands->Submit();
        if (!CheckReadback(device, *readback, bytes))
            return false;
    }
    return true;
}

bool CheckPixels(slop::Device& owner, const slop::Texture& texture,
                 std::span<const std::byte> expected,
                 std::optional<glm::uvec2> pixel = std::nullopt) {
    const auto size = static_cast<std::uint32_t>(expected.size());
    auto readback = owner.CreateBuffer(
        {.Size = size,
         .Usage = slop::BufferUsageFlags::MAP_READ | slop::BufferUsageFlags::COPY_DST});
    if (readback->GetSize() != size)
        return false;
    auto commands = owner.CreateCommandBuffer();
    {
        auto pass = commands->BeginCopyPass();
        if (pixel)
            pass->CopyTextureToBuffer(texture, pixel->x, pixel->y, *readback);
        else
            pass->CopyTextureToBuffer(texture, 0, 0, *readback,
                                      {texture.GetWidth(), texture.GetHeight()});
    }
    commands->Submit();

    return CheckReadback(owner, *readback, expected);
}

bool CheckBufferCopies(slop::Device& device) {
    namespace flags = slop::BufferUsageFlags;
    constexpr std::array<std::uint32_t, 2> pixels{0xff0000ffu, 0xff00ff00u};
    auto upload = device.CreateBuffer({sizeof(std::uint32_t), flags::MAP_WRITE | flags::COPY_SRC});
    constexpr auto usage = flags::COPY_DST | flags::COPY_SRC | flags::VERTEX;
    auto combined = device.CreateBuffer({sizeof(pixels), usage});
    if (combined->GetUsage() != usage)
        return false;
    auto texture = device.CreateTexture(
        {2, 1, slop::TextureFormat::RGBA8_UNORM, slop::TextureUsageFlags::SAMPLED});
    auto commands = device.CreateCommandBuffer();
    {
        auto pass = commands->BeginCopyPass();
        // Remapping before submission must preserve the first recorded copy.
        std::uint32_t offset = 0;
        for (const auto pixel : pixels) {
            auto bytes = upload->Map();
            if (bytes.size() != sizeof(pixel))
                return false;
            std::memcpy(bytes.data(), &pixel, sizeof(pixel));
            upload->Unmap();
            pass->CopyBufferToBuffer(*upload, *combined, sizeof(pixel), 0, offset);
            offset += sizeof(pixel);
        }
        pass->CopyBufferToTexture(*combined, *texture);
    }
    commands->Submit();
    return CheckPixels(device, *texture, std::as_bytes(std::span(pixels)));
}

bool CheckRendererTarget(slop::Device& device, slop::AssetManager& assets) {
    using namespace slop;
    struct UnusedWindow final : Swapchain {
        bool EncodesSRGB() const override { throw std::logic_error("Unexpected swapchain access"); }
    } window;
    constexpr auto format = TextureFormat::RGBA8_SRGB;
    RenderContext context{device, window, assets, format};
    Renderer renderer(context, std::make_unique<RenderPipeline2D>());
    auto target = device.CreateTexture({4, 2, format, TextureUsageFlags::COLOR_TARGET});
    Canvas2D scene({4, 2}), overlay({4, 2});
    scene.Begin({4, 2});
    overlay.Begin({4, 2});
    scene.FillRect({0, 0}, {4, 2}, {1, 0, 0, 1});
    overlay.FillRect({2, 0}, {2, 2}, {0, 1, 0, 1});
    auto commands = device.CreateCommandBuffer();
    renderer.RenderTo(*commands, *target, scene.GetScene(), scene.GetCamera(), &overlay);
    if (commands->GetRenderStats().RenderPasses != 2)
        return false;
    commands->Submit();
    constexpr std::array<std::uint8_t, 4> red{255, 0, 0, 255}, green{0, 255, 0, 255};
    if (!CheckPixels(device, *target, std::as_bytes(std::span(red)), glm::uvec2{0, 0}) ||
        !CheckPixels(device, *target, std::as_bytes(std::span(green)), glm::uvec2{3, 1}))
        return false;

    // Reuse the pipeline across a resize. A canvas used as the scene is only drawn once.
    target = device.CreateTexture({8, 4, format, TextureUsageFlags::COLOR_TARGET});
    commands = device.CreateCommandBuffer();
    renderer.RenderTo(*commands, *target, scene.GetScene(), scene.GetCamera(), &scene);
    if (commands->GetRenderStats().RenderPasses != 1)
        return false;
    commands->Submit();
    if (!CheckPixels(device, *target, std::as_bytes(std::span(red)), glm::uvec2{7, 3}))
        return false;

    // A post-process final pass uses the output format, not its HDR intermediate format.
    PostProcess2D post(TextureFormat::RGBA16_FLOAT);
    post.Init(context);
    auto effect = post.CreateEffect(context, "blur", PostProcess2D::Output::FINAL);
    commands = device.CreateCommandBuffer();
    std::unique_ptr<Texture> intermediate;
    auto binding = post.PrepareTarget(device, {8, 4}, intermediate);
    {
        auto pass = commands->BeginRenderPass(
            ColorAttachment{.Texture = intermediate.get(), .ClearColor = {0, 1, 0, 1}});
    }
    PostProcess2D::Draw(*commands, *effect, {binding}, target.get(), glm::vec4(0));
    commands->Submit();
    if (!CheckPixels(device, *target, std::as_bytes(std::span(green)), glm::uvec2{3, 1}))
        return false;

    renderer.SetPipeline(std::make_unique<ForwardRenderPipeline>());
    commands = device.CreateCommandBuffer();
    renderer.RenderTo(*commands, *target, {}, scene.GetCamera(), &overlay);
    commands->Submit();
    return CheckPixels(device, *target, std::as_bytes(std::span(green)), glm::uvec2{7, 3});
}

bool CheckOffscreen(slop::Device& device, slop::AssetManager& assets) {
    using namespace slop;
    auto source =
        device.CreateTexture({4, 2, TextureFormat::RGBA16_FLOAT,
                              TextureUsageFlags::COLOR_TARGET | TextureUsageFlags::SAMPLED});
    auto output =
        device.CreateTexture({3, 2, TextureFormat::RGBA8_UNORM, TextureUsageFlags::COLOR_TARGET});
    auto sampler = device.CreateSampler({});
    const auto& vertex = assets.LoadShader("fullscreen", ShaderStage::VERTEX);
    const auto& fragment =
        assets.LoadShader("blur", ShaderStage::FRAGMENT, {.UniformBuffers = 1, .Samplers = 1});
    auto pipeline = device.CreateGraphicsPipeline(nullptr, vertex, fragment, {},
                                                  {.ColorFormat = output->GetFormat()});
    auto commands = device.CreateCommandBuffer();
    {
        auto pass = commands->BeginRenderPass(
            ColorAttachment{.Texture = source.get(), .ClearColor = {2.f, 0.25f, 0.f, 1.f}});
        if (pass->GetAspectRatio() != 2.f)
            return false;
    }
    // Sample the first pass in the same command buffer, without acquiring a drawable.
    struct BlurUniform {
        float X, Y;
        std::uint32_t EncodeSRGB;
    };
    PostProcess2D::Draw(*commands, *pipeline, {{*source, *sampler}}, output.get(),
                        BlurUniform{0.25f, 0.f, 0});
    {
        auto pass = commands->BeginRenderPass(
            ColorAttachment{.Texture = output.get(), .LoadOp = LoadOp::LOAD});
        if (pass->GetAspectRatio() != 1.5f)
            return false;
    }
    commands->Submit();
    std::array<std::uint8_t, 4> expected[6];
    for (auto& pixel : expected)
        pixel = {255, 64, 0, 255};
    // Raw half-float encodings of the clear color (2, 0.25, 0, 1).
    constexpr std::array<std::uint16_t, 4> hdr{0x4000, 0x3400, 0, 0x3c00};
    return CheckPixels(device, *output, std::as_bytes(std::span(expected))) &&
           CheckPixels(device, *source, std::as_bytes(std::span(hdr)), glm::uvec2{0, 0});
}

bool CheckUintTarget(slop::Device& device) {
    using namespace slop;
    constexpr auto format = TextureFormat::R32_UINT;
    auto target = device.CreateTexture({3, 2, format, TextureUsageFlags::COLOR_TARGET});
    constexpr std::string_view source = R"(
        @vertex fn vertex(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
            let xy = array(vec2f(-1, -1), vec2f(3, -1), vec2f(-1, 3));
            return vec4f(xy[i], 0, 1);
        }
        @fragment fn fragment(@builtin(position) p: vec4f) -> @location(0) u32 {
            if (p.x < 1.0) { discard; }
            return select(0xfffffffdu + u32(p.x), 40u + u32(p.x), p.y > 1.0);
        }
    )";
    const std::span code(reinterpret_cast<const std::uint8_t*>(source.data()), source.size());
    auto vs = device.CreateShader(ShaderStage::VERTEX, ShaderFormat::WGSL, code, "vertex");
    auto fs = device.CreateShader(ShaderStage::FRAGMENT, ShaderFormat::WGSL, code, "fragment");
    auto pipeline = device.CreateGraphicsPipeline(nullptr, *vs, *fs, {}, {.ColorFormat = format});
    auto commands = device.CreateCommandBuffer();
    {
        auto pass = commands->BeginRenderPass(
            ColorAttachment{.Texture = target.get(), .ClearColor = {0, 0, 0, 0}});
        pass->BindGraphicsPipeline(*pipeline);
        pass->Draw(3);
    }
    commands->Submit();
    // The discarded pixel keeps the clear value. The other two would round together in float32.
    constexpr std::array<std::uint32_t, 6> expected{0, 0xfffffffeu, 0xffffffffu, 0, 41, 42};
    return CheckPixels(device, *target, std::as_bytes(std::span(expected))) &&
           CheckPixels(device, *target, std::as_bytes(std::span(expected).last(1)),
                       glm::uvec2{2, 1});
}

bool CheckDepth(slop::Device& device) {
    using namespace slop;
    constexpr auto format = TextureFormat::DEPTH16_UNORM;
    auto depth = device.CreateTexture(
        {1, 1, format, TextureUsageFlags::DEPTH_STENCIL_TARGET | TextureUsageFlags::SAMPLED});
    auto color =
        device.CreateTexture({1, 1, TextureFormat::RGBA8_UNORM, TextureUsageFlags::COLOR_TARGET});
    // Two fullscreen triangles share XY. Near fragments are red and far fragments are blue.
    constexpr std::string_view source = R"(
        @group(1) @binding(0) var<uniform> z: f32;
        @vertex fn vertex(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
            let xy = array(vec2f(-1, -1), vec2f(3, -1), vec2f(-1, 3));
            return vec4f(xy[i], z, 1);
        }
        @fragment fn fragment(@builtin(position) p: vec4f) -> @location(0) vec4f {
            return select(vec4f(1,0,0,1), vec4f(0,0,1,1), p.z > 0.5);
        }
        @fragment fn depthOnly() {}
    )";
    const std::span code(reinterpret_cast<const std::uint8_t*>(source.data()), source.size());
    auto vs = device.CreateShader(ShaderStage::VERTEX, ShaderFormat::WGSL, code, "vertex",
                                  {.UniformBuffers = 1});
    auto fs = device.CreateShader(ShaderStage::FRAGMENT, ShaderFormat::WGSL, code, "fragment");
    using Pixel = std::array<std::uint8_t, 4>;
    constexpr Pixel red{255, 0, 0, 255}, blue{0, 0, 255, 255}, green{0, 255, 0, 255};
    const auto draw = [](CommandBuffer& commands, RenderPass& pass, float z) {
        commands.PushVertexUniformData(0, std::as_bytes(std::span{&z, 1}));
        pass.Draw(3);
    };
    const auto check = [&](DepthState state, float clear, Pixel expected) {
        auto pipeline = device.CreateGraphicsPipeline(
            nullptr, *vs, *fs, {}, {.ColorFormat = color->GetFormat(), .Depth = state});
        auto commands = device.CreateCommandBuffer();
        {
            auto pass = commands->BeginRenderPass(
                ColorAttachment{.Texture = color.get(), .ClearColor = {0, 1, 0, 1}},
                DepthAttachment{.Texture = *depth, .ClearDepth = clear});
            pass->BindGraphicsPipeline(*pipeline);
            draw(*commands, *pass, 0.f);
            draw(*commands, *pass, 0.75f);
        }
        commands->Submit();
        if (CheckPixels(device, *color, std::as_bytes(std::span(expected))))
            return true;
        log::Error("Depth mismatch for compare op {}, clear {}, test {}, write {}",
                   static_cast<int>(state.CompareOp), clear, state.EnableTest, state.EnableWrite);
        return false;
    };
    if (!check({format, CompareOp::LESS}, 1, red) ||
        !check({.Format = format, .EnableWrite = false}, 1, blue) ||
        !check({.Format = format, .CompareOp = CompareOp::NEVER, .EnableTest = false}, 1, blue) ||
        !check({format, CompareOp::NEVER}, 1, green) ||
        !check({format, CompareOp::EQUAL}, 0, red) ||
        !check({format, CompareOp::LESS_OR_EQUAL}, 0, red) ||
        !check({format, CompareOp::GREATER}, 0, blue) ||
        !check({format, CompareOp::GREATER_OR_EQUAL}, 0, blue) ||
        !check({format, CompareOp::NOT_EQUAL}, 0, blue) ||
        !check({format, CompareOp::ALWAYS}, 1, blue))
        return false;

    auto empty = device.CreateShader(ShaderStage::FRAGMENT, ShaderFormat::WGSL, code, "depthOnly");
    auto prepass =
        device.CreateGraphicsPipeline(nullptr, *vs, *empty, {}, {.Depth = DepthState{format}});
    auto shaded = device.CreateGraphicsPipeline(
        nullptr, *vs, *fs, {}, {.ColorFormat = color->GetFormat(), .Depth = DepthState{format}});
    auto commands = device.CreateCommandBuffer();
    {
        auto pass = commands->BeginRenderPass(
            std::nullopt, DepthAttachment{.Texture = *depth, .StoreOp = StoreOp::STORE});
        pass->BindGraphicsPipeline(*prepass);
        draw(*commands, *pass, 0.25f);
    }
    {
        auto pass = commands->BeginRenderPass(
            ColorAttachment{.Texture = color.get(), .ClearColor = {0, 1, 0, 1}},
            DepthAttachment{.Texture = *depth, .LoadOp = LoadOp::LOAD});
        pass->BindGraphicsPipeline(*shaded);
        draw(*commands, *pass, 0.75f);
    }
    commands->Submit();
    return CheckPixels(device, *color, std::as_bytes(std::span(green)));
}

bool CheckMeshInstances(slop::Device& device, slop::AssetManager& assets) {
    using namespace slop;
    // Leave a gap before the mesh so both the base vertex and first index matter.
    ModelData data;
    const auto texel = [](std::byte r, std::byte g, std::byte b) {
        return Image{1, 1, {r, g, b, std::byte{255}}};
    };
    constexpr std::byte full{255}, mid{128}, zero{0};
    data.Images = {texel(full, full, zero), texel(full, mid, mid), texel(zero, mid, mid),
                   texel(full, full, full)};
    data.Materials = {
        {.BaseColorFactor = {0.8f, 1, 1, 1}, .BaseColorImage = 0, .NormalImage = 1},
        {.NormalImage = 2},
    };
    data.Vertices = {
        {},
        {{-0.75f, -0.75f, 0}, {1, 1, 1}, {}, {0, 0, 1}, {1, 0, 0, 1}},
        {{0.75f, -0.75f, 0}, {1, 1, 1}, {}, {0, 0, 1}, {1, 0, 0, 1}},
        {{0, 0.75f, 0}, {1, 1, 1}, {}, {0, 0, 1}, {1, 0, 0, 1}},
    };
    data.Indices = {0, 0, 0, 0, 1, 2};
    data.Meshes.push_back({1, 3, 3, 3, {{0, 3, 0}}});
    for (float x : {-2.f, 2.f}) {
        data.Roots.push_back(data.Nodes.size());
        data.Nodes.push_back({glm::translate(glm::mat4(1.f), {x, 0.f, 0.f}), 0, {}});
    }
    data.Nodes[0].Name = "Hand.R";
    data.Nodes[1].Name = "Hand.L";
    data.Nodes.push_back({glm::mat4(1.f), {}, {0, 1}, "Rig"});
    data.Roots = {2};
    Model model(device, data);
    flecs::world world;
    auto root = world.entity().set<Transform>({}).emplace<MeshRenderer>(model);
    ExpandModel3D(root, model);
    const auto& nodes = root.get<ModelNodes>();
    const auto rig = nodes.Find("Rig");
    auto right = nodes.Find("Hand.R");
    const auto left = nodes.Find("Hand.L");
    if (root.has<MeshRenderer>() || nodes.Entities.size() != 3 || !rig || !right || !left ||
        rig.has<MeshRenderer>() || right.parent() != rig || left.parent() != rig ||
        right.get<ModelNode>().Index != 0 || right.get<MeshRenderer>().MeshIndex != 0 ||
        &right.get<MeshRenderer>().Model.get() != &model || CurrentWorldMatrix(right)[3].x != -2.f)
        return false;
    right.get_mut<Transform>().Position.x += 2.f;
    if (CurrentWorldMatrix(right)[3].x != 0.f || CurrentWorldMatrix(left)[3].x != 2.f)
        return false;
    UploadBatch upload;
    model.QueueUpload(upload, data);
    upload.Submit(device);

    auto target =
        device.CreateTexture({3, 1, TextureFormat::RGBA8_UNORM, TextureUsageFlags::COLOR_TARGET});
    const auto& vs = assets.LoadShader("mesh", ShaderStage::VERTEX, {.UniformBuffers = 3});
    const auto& fs = assets.LoadShader("mesh_normals", ShaderStage::FRAGMENT,
                                       {.UniformBuffers = 1, .Samplers = 2});
    auto pipeline = device.CreateGraphicsPipeline(
        nullptr, vs, fs, Vertex::GetLayout(),
        {.CullMode = CullMode::BACK, .ColorFormat = target->GetFormat()});
    auto sampler = device.CreateSampler({});
    const TextureBinding fallback{model.GetTexture(3), *sampler};
    Camera camera;
    camera.SetPerspective(glm::radians(90.f), 0.1f, 10.f);
    camera.SetAspectRatio(3.f);
    camera.SetPosition({0, 0, 1});
    const auto vp = camera.GetViewProjectionMatrix();
    const auto render = [&](bool textured, bool single = false) {
        auto commands = device.CreateCommandBuffer();
        {
            auto pass = commands->BeginRenderPass(ColorAttachment{.Texture = target.get()});
            pass->BindGraphicsPipeline(*pipeline);
            commands->PushVertexUniformData(0, std::as_bytes(std::span{&vp, 1}));
            const auto bind = [&](const MaterialData& material) {
                const MaterialData solid{.BaseColorFactor = {0, 0, 1, 1}};
                mesh_preview_layout.Bind(*commands, *pass, model, textured ? material : solid,
                                         fallback);
            };
            if (single)
                model.Draw(*commands, *pass, CurrentWorldMatrix(right), bind,
                           right.get<MeshRenderer>().MeshIndex);
            else
                model.Draw(*commands, *pass, glm::mat4(1.f), bind);
            if (textured) {
                // Shift the left instance to the middle. Replace only the normal map,
                // retaining the yellow base texture and material uniform from the first draw.
                const auto shifted = glm::translate(vp, {2.f, 0.f, 0.f});
                commands->PushVertexUniformData(0, std::as_bytes(std::span{&shifted, 1}));
                const TextureBinding normal{model.GetTexture(2), *sampler};
                pass->BindFragmentSamplers(1, std::span{&normal, 1});
                pass->DrawIndexed(3, 3, 1);
            }
        }
        commands->Submit();
        return commands->GetRenderStats();
    };
    constexpr std::uint8_t center[] = {0, 0, 0, 255, 0, 0, 255, 255, 0, 0, 0, 255};
    if (render(false, true).Triangles != 1 ||
        !CheckPixels(device, *target, std::as_bytes(std::span(center))))
        return false;
    const auto stats = render(false);
    constexpr std::uint8_t solid[] = {0, 0, 255, 255, 0, 0, 0, 255, 0, 0, 255, 255};
    if (stats.IndexedDrawCalls != 1 || stats.Triangles != 2 ||
        !CheckPixels(device, *target, std::as_bytes(std::span(solid))))
        return false;
    render(true);
    constexpr std::uint8_t mapped[] = {204, 128, 0, 255, 0, 128, 0, 255, 204, 128, 0, 255};
    return CheckPixels(device, *target, std::as_bytes(std::span(mapped)));
}

bool CheckLighting(slop::Device& device, slop::AssetManager& assets) {
    using namespace slop;
    // A white triangle faces the camera. The center pixel is at the world origin.
    ModelData data;
    data.Images.push_back({1, 1, std::vector<std::byte>(4, std::byte{255})});
    data.Materials.emplace_back();
    data.Vertices = {
        {{-1, -1, 0}, {1, 1, 1}, {}, {0, 0, 1}},
        {{1, -1, 0}, {1, 1, 1}, {}, {0, 0, 1}},
        {{0, 1, 0}, {1, 1, 1}, {}, {0, 0, 1}},
    };
    data.Indices = {0, 1, 2};
    data.Meshes.push_back({0, 3, 0, 3, {{0, 3, 0}}});
    data.Nodes.push_back({glm::mat4(1.f), 0, {}});
    data.Roots.push_back(0);
    Model model(device, data);
    UploadBatch upload;
    model.QueueUpload(upload, data);
    upload.Submit(device);

    const auto& vs = assets.LoadShader("mesh", ShaderStage::VERTEX, {.UniformBuffers = 3});
    const auto& fs = assets.LoadShader("mesh_no_shadows", ShaderStage::FRAGMENT,
                                       {.UniformBuffers = 2, .Samplers = 2});
    auto target =
        device.CreateTexture({1, 1, TextureFormat::RGBA8_UNORM, TextureUsageFlags::COLOR_TARGET});
    auto pipeline = device.CreateGraphicsPipeline(nullptr, vs, fs, Vertex::GetLayout(),
                                                  {.ColorFormat = target->GetFormat()});
    auto sampler = device.CreateSampler({});
    const TextureBinding fallback{model.GetTexture(0), *sampler};
    Camera camera;
    camera.SetPosition({0, 0, 1});
    RenderScene scene;
    const auto check = [&](std::array<std::uint8_t, 4> expected) {
        auto commands = device.CreateCommandBuffer();
        {
            auto pass = commands->BeginRenderPass(ColorAttachment{.Texture = target.get()});
            pass->BindGraphicsPipeline(*pipeline);
            PushMeshFrameUniforms(*commands, camera, scene, false);
            model.Draw(*commands, *pass, glm::mat4(1.f), [&](const MaterialData& material) {
                lit_material_layout.Bind(*commands, *pass, model, material, fallback);
            });
        }
        commands->Submit();
        return CheckPixels(device, *target, std::as_bytes(std::span(expected)));
    };

    // Ambient is 0.2. Each light adds to one channel, with inverse-square falloff.
    if (!check({51, 51, 51, 255}))
        return false;
    scene.Sun =
        DirectionalLight{.SurfaceToLight = {0, 0, 1}, .Color = {1, 0, 0}, .Intensity = 0.2f};
    scene.PointLights.push_back({.Position = {0, 0, 2}, .Color = {0, 1, 0}, .Intensity = 1.6f});
    scene.SpotLights.push_back({.Position = {0, 0, 1}, .Color = {0, 0, 1}, .Intensity = 0.6f});
    if (!check({102, 153, 204, 255}))
        return false;
    scene.SpotLights.front().Forward = {1, 0, 0};
    if (!check({102, 153, 51, 255}))
        return false;

    // A 3x3 depth map gives each PCF tap its own texel. Only the red sun casts shadows.
    scene.SpotLights.front().Forward = {0, 0, -1};
    scene.Sun->Intensity = 0.6f;
    const auto& shadow_vs = assets.LoadShader("shadow", ShaderStage::VERTEX, {.UniformBuffers = 2});
    const auto& shadow_fs = assets.LoadShader("shadow", ShaderStage::FRAGMENT);
    const auto& shaded_fs =
        assets.LoadShader("mesh", ShaderStage::FRAGMENT, {.UniformBuffers = 2, .Samplers = 3});
    auto shadow_map = device.CreateTexture(
        {3, 3, TextureFormat::DEPTH16_UNORM,
         TextureUsageFlags::DEPTH_STENCIL_TARGET | TextureUsageFlags::SAMPLED});
    auto layout = Vertex::GetLayout();
    layout.Attributes = layout.Attributes.first(1);
    auto shadow = device.CreateGraphicsPipeline(nullptr, shadow_vs, shadow_fs, layout,
                                                {.Depth = DepthState{shadow_map->GetFormat()}});
    auto shaded = device.CreateGraphicsPipeline(nullptr, vs, shaded_fs, Vertex::GetLayout(),
                                                {.ColorFormat = target->GetFormat()});
    const auto light_vp = glm::orthoRH_ZO(-1.f, 1.f, -1.f, 1.f, -1.f, 1.f);
    const auto check_shadow = [&](float scale, float z, std::uint8_t red) {
        auto commands = device.CreateCommandBuffer();
        {
            auto pass = commands->BeginRenderPass(
                std::nullopt, DepthAttachment{.Texture = *shadow_map, .StoreOp = StoreOp::STORE});
            pass->BindGraphicsPipeline(*shadow);
            commands->PushVertexUniformData(0, std::as_bytes(std::span{&light_vp, 1}));
            const auto occluder =
                glm::scale(glm::translate(glm::mat4(1.f), {0, 0, z}), {scale, scale, 1.f});
            model.Draw(*commands, *pass, occluder);
        }
        {
            auto pass = commands->BeginRenderPass(ColorAttachment{.Texture = target.get()});
            pass->BindGraphicsPipeline(*shaded);
            const TextureBinding map{*shadow_map, *sampler};
            pass->BindFragmentSamplers(1, std::span{&map, 1});
            PushMeshFrameUniforms(*commands, camera, scene, false, light_vp);
            model.Draw(*commands, *pass, glm::mat4(1.f), [&](const MaterialData& material) {
                forward_material_layout.Bind(*commands, *pass, model, material, fallback);
            });
        }
        commands->Submit();
        const std::uint8_t expected[] = {red, 153, 204, 255};
        return CheckPixels(device, *target, std::as_bytes(std::span(expected)));
    };
    // Behind the receiver, covering only the center tap, then covering all nine taps.
    return check_shadow(3.f, -0.5f, 204) && check_shadow(0.5f, 0.5f, 187) &&
           check_shadow(3.f, 0.5f, 51);
}

} // namespace

int main() try {
    // Exercise teardown and creation again without SDL or a window.
    for (int i = 0; i < 2; ++i) {
        const auto device = slop::CreateDevice(slop::Backend::Dawn);
        const std::string_view driver = device->GetDriverName();
        if (driver.empty() || driver == "unknown")
            return 1;
#ifdef __APPLE__
        if (driver != "metal")
            return 1;
#endif
        if (!device->SupportsShaderFormat(slop::ShaderFormat::WGSL))
            return 1;
        if (i == 0 && (!CheckParticleReload(*device) || !CheckAnimationReload(*device) ||
                       !CheckSceneLoad(*device)))
            return 1;
        slop::AssetManager assets(*device);
        if (!CheckGameRuntime(assets) || !CheckRuntime3D(assets) ||
            !CheckReadbackLifetime(*device) || !CheckBufferCopies(*device) ||
            !CheckRendererTarget(*device, assets) || !CheckOffscreen(*device, assets) ||
            !CheckUintTarget(*device) || !CheckDepth(*device) ||
            !CheckMeshInstances(*device, assets) || !CheckLighting(*device, assets))
            return 1;
        if (assets.LoadShader("rectangle", slop::ShaderStage::FRAGMENT, {.UniformBuffers = 1})
                .GetStage() != slop::ShaderStage::FRAGMENT)
            return 1;
        for (const auto* shader : {"triangle", "quad", "sprite"}) {
            for (auto stage : {slop::ShaderStage::VERTEX, slop::ShaderStage::FRAGMENT}) {
                slop::ShaderResources resources{};
                if (std::string_view(shader) != "triangle") {
                    resources.UniformBuffers = 1;
                    if (stage == slop::ShaderStage::FRAGMENT)
                        resources.Samplers = std::string_view(shader) == "sprite"
                                                 ? slop::SpriteBatch::texture_slots
                                                 : 1;
                }
                if (assets.LoadShader(shader, stage, resources).GetStage() != stage)
                    return 1;
            }
        }

        // A six-byte index copy needs padding both between uploads and at the end.
        constexpr std::uint16_t indices[] = {0, 1, 2};
        constexpr float positions[] = {0.f, 1.f, -1.f, -1.f, 1.f, -1.f};
        auto index = device->CreateBuffer(
            {.Size = sizeof(indices),
             .Usage = slop::BufferUsageFlags::INDEX | slop::BufferUsageFlags::COPY_DST});
        auto vertex = device->CreateBuffer(
            {.Size = sizeof(positions),
             .Usage = slop::BufferUsageFlags::VERTEX | slop::BufferUsageFlags::COPY_DST});
        if (index->GetSize() != sizeof(indices) || vertex->GetSize() != sizeof(positions))
            return 1;
        // Both textures start at nonzero offsets in one mixed batch.
        auto narrow = device->CreateTexture(
            {3, 3, slop::TextureFormat::RGBA8_UNORM, slop::TextureUsageFlags::SAMPLED});
        auto aligned = device->CreateTexture(
            {64, 2, slop::TextureFormat::RGBA8_SRGB, slop::TextureUsageFlags::SAMPLED});
        std::array<std::byte, 3 * 3 * 4 + 64 * 2 * 4> pixels{};
        for (std::size_t j = 0; j < pixels.size(); ++j)
            pixels[j] = static_cast<std::byte>((j + j / 256) % 256);
        const auto small = std::span(pixels).first(3 * 3 * 4);
        const auto large = std::span(pixels).subspan(small.size());
        slop::UploadBatch upload;
        upload.Add(std::as_bytes(std::span(indices)), *index);
        upload.Add(small, *narrow);
        upload.Add(large, *aligned);
        upload.Add(std::as_bytes(std::span(positions)), *vertex);
        upload.Add(std::as_bytes(std::span(indices)), *index);
        upload.Submit(*device);
        if (!CheckPixels(*device, *narrow, small) || !CheckPixels(*device, *aligned, large))
            return 1;
    }

    // Some Dawn archives override libc++ filebuf and break the exclusive
    // create mode used when saving .slop files.
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path =
        std::filesystem::temp_directory_path() / ("slop_dawn_" + std::to_string(stamp));
    std::ofstream file(path, std::ios::binary | std::ios::noreplace);
    if (!file)
        return 1;
    file << "slop";
    file.close();
    return std::filesystem::remove(path) && file ? 0 : 1;
} catch (const slop::log::FatalError&) {
    return 1;
}
