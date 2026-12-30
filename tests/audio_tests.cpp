#include "engine/app/project.h"
#include "engine/audio/audio_system.h"
#include "engine/components/animation_player.h"
#include "engine/components/audio_source.h"
#include "engine/ecs/pipeline.h"
#include "engine/modules/modules.h"
#include "engine/serialization/slop_file.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#define CHECK(expr)                                                                                \
    do {                                                                                           \
        if (!(expr)) {                                                                             \
            std::fprintf(stderr, "Line %d: %s failed\n", __LINE__, #expr);                         \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)

int main() {
    using enum slop::AnimationEventType;
    const slop::AnimationClip timeline(
        {slop::AnimationTrack<float>("AudioSource.Volume", {{0, 1}, {1, 0}})},
        {{0, PLAY_AUDIO, ""}, {.25, PAUSE_AUDIO, ""}, {.5, PLAY_AUDIO, ""}, {1, STOP_AUDIO, ""}});
    slop::AnimationLibrary library;
    library.AddClip("audio", timeline);
    flecs::world world;
    world.import<slop::AnimationModule>();
    world.set<slop::OneShotLimits>({.MaxVoices = 3, .MaxPerClip = 2});
    world.import<slop::AudioModule>();
    auto& audio = world.get_mut<slop::AudioSystem>();
    if (!audio.IsAvailable())
        return 77;

    using enum slop::AudioBus;
    for (auto bus : {MASTER, MUSIC, SFX, UI})
        CHECK(audio.GetVolume(bus) == 1.f);
    audio.SetVolume(MUSIC, .25f);
    audio.SetVolume(MASTER, .5f);
    audio.SetVolume(UI, -1.f);
    audio.SetVolume(SFX, 2.f);
    CHECK(audio.GetVolume(MUSIC) == .25f);
    CHECK(audio.GetVolume(MASTER) == .5f);
    CHECK(audio.GetVolume(UI) == 0.f);
    CHECK(audio.GetVolume(SFX) == 1.f);

    // 100 ms of silence, 8 kHz mono PCM. No game assets or audible test sounds.
    constexpr char header[] = "RIFF\x44\x06\x00\x00WAVEfmt \x10\x00\x00\x00\x01\x00\x01\x00"
                              "\x40\x1f\x00\x00\x80\x3e\x00\x00\x02\x00\x10\x00"
                              "data\x40\x06\x00\x00";
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    slop::ProjectDefinition project;
    project.Assets = std::filesystem::temp_directory_path() / ("slop_audio_" + std::to_string(stamp));
    const auto path = project.Assets / "sounds/ui/click.wav";
    std::filesystem::create_directories(path.parent_path());
    {
        std::ofstream file(path, std::ios::binary);
        file.write(header, sizeof(header) - 1);
        file << std::string(1600, '\0');
        CHECK(file.good());
    }
    CHECK(!audio.GetClip("sounds/ui/click"));
    const auto cue_path = project.Assets / "click.slop";
    std::ofstream(cue_path) << R"(version: 1
type: audio_cue
clip: sounds/ui/click
bus: ui
volume: 0.8
pitch: [0.95, 1.05]
priority: 10
duck_seconds: 0.5
restart_oldest: true
)";
    project.IndexAssets();
    const auto cue = std::get<slop::AudioCue>(slop::LoadSlopFile(cue_path));
    CHECK(cue.Bus == UI && cue.Volume == .8f && cue.MinPitch == .95f && cue.MaxPitch == 1.05f);
    CHECK(!audio.PlayOneShot(cue));
    audio.Preload(project);
    const auto* clip = audio.GetClip("sounds/ui/click");
    CHECK(clip && !audio.GetClip("click"));
    auto load_copy = [&](const char* suffix) {
        auto copy = path;
        copy += suffix;
        std::filesystem::copy_file(path, copy);
        const auto* loaded = audio.LoadClip(copy);
        std::filesystem::remove(copy);
        return loaded;
    };
    const auto* other = load_copy(".other.wav");
    const auto* alert = load_copy(".alert.wav");
    CHECK(other && alert);
    std::filesystem::remove_all(project.Assets);
    CHECK(audio.GetClip("sounds/ui/click") == clip && audio.LoadClip(path) == clip);
    CHECK(audio.PlayOneShot(cue));
    CHECK(audio.PlayOneShot(cue));
    CHECK(cue.DuckSeconds == .5f && cue.RestartOldest);
    CHECK(audio.PlayOneShot(cue, {.Pan = .3f, .PitchScale = .9f, .VolumeScale = .5f}));
    audio.ReleaseMusic();
    CHECK(!audio.PlayOneShot(*clip, {.Priority = 9}));
    CHECK(audio.PlayOneShot(*clip, {.Priority = 11}));
    audio.StopOneShots();
    auto animated = world.entity().set<slop::AudioSource>({.Clip = clip, .Loop = true})
                        .emplace<slop::AnimationPlayer>(library);
    animated.get_mut<slop::AnimationPlayer>().Play("audio");
    slop::RunFrame(world, .125f);
    CHECK(audio.IsPlaying());
    slop::RunFrame(world, .125f);
    CHECK(!audio.IsPlaying());
    slop::RunFrame(world, .25f);
    CHECK(audio.IsPlaying());
    slop::RunFrame(world, .5f);
    CHECK(!audio.IsPlaying());
    animated.destruct();
    auto frame = [&] { slop::RunFrame(world, .01f); };
    auto source = world.entity().set<slop::AudioSource>({.Clip = clip, .Loop = true});
    frame();
    CHECK(!audio.IsPlaying());
    source.emit<slop::PlayAudio>();
    frame();
    CHECK(audio.IsPlaying());
    // Changing the route of a live voice must not require a new PlayAudio event.
    source.get_mut<slop::AudioSource>().Bus = UI;
    frame();
    CHECK(audio.IsPlaying());
    source.get_mut<slop::AudioSource>().Bus = MASTER;
    frame();
    CHECK(audio.IsPlaying());
    source.emit<slop::PauseAudio>();
    frame();
    CHECK(!audio.IsPlaying());
    source.emit<slop::PlayAudio>();
    frame();
    CHECK(audio.IsPlaying());
    source.emit<slop::StopAudio>();
    frame();
    CHECK(!audio.IsPlaying());

    source.remove<slop::AudioSource>();
    source.set<slop::AudioSource>({.Clip = clip, .Loop = true, .PlayOnAwake = true});
    frame();
    CHECK(audio.IsPlaying());
    source.remove<slop::AudioSource>();
    CHECK(!audio.IsPlaying());
    source.set<slop::AudioSource>({.Clip = clip, .Loop = true, .PlayOnAwake = true});
    frame();
    CHECK(audio.IsPlaying());
    auto second = world.entity().set<slop::AudioSource>({.Clip = clip, .Loop = true});
    second.emit<slop::PlayAudio>();
    frame();
    source.emit<slop::PauseAudio>();
    frame();
    CHECK(audio.IsPlaying());
    second.destruct();
    CHECK(!audio.IsPlaying());
    source.emit<slop::PlayAudio>();
    frame();
    CHECK(audio.IsPlaying());
    source.destruct();
    CHECK(!audio.IsPlaying());

    auto once = world.entity().set<slop::AudioSource>({.Clip = clip, .PlayOnAwake = true});
    frame();
    CHECK(audio.IsPlaying());
    for (int i = 0; i < 200 && audio.IsPlaying(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        frame();
    }
    frame();
    CHECK(!audio.IsPlaying());
    once.emit<slop::PlayAudio>();
    frame();
    CHECK(audio.IsPlaying());
    once.destruct();
    auto music = world.entity().set<slop::AudioSource>(
        {.Clip = clip, .Loop = true, .PlayOnAwake = true, .Bus = MUSIC});
    frame();
    CHECK(audio.PlayOneShot(*clip));
    CHECK(audio.PlayOneShot(*clip, UI));
    CHECK(!audio.PlayOneShot(*clip));
    CHECK(audio.PlayOneShot(*clip, {.RestartOldest = true}));
    CHECK(audio.PlayOneShot(*clip, {.Priority = 1}));
    CHECK(audio.PlayOneShot(*clip, {.Priority = 1}));
    CHECK(!audio.PlayOneShot(*clip, {.RestartOldest = true}));

    // Both copies have priority 1. The third slot is shared across all buses.
    CHECK(audio.PlayOneShot(*other, {.Volume = .5f, .Pitch = .9f, .Pan = -.25f}));
    CHECK(!audio.PlayOneShot(*alert, {.Bus = UI, .RestartOldest = true}));
    CHECK(audio.PlayOneShot(*alert, {.Bus = UI, .DuckSeconds = .5f, .Priority = 1}));
    CHECK(!audio.PlayOneShot(*other, {.Priority = 1}));
    CHECK(audio.PlayOneShot(*clip, {.Priority = 1, .RestartOldest = true}));
    slop::RunFrame(world, .1f);
    CHECK(audio.GetVolume(MUSIC) == .25f);
    audio.SetVolume(MUSIC, .75f);
    audio.DuckMusic(.1f);
    slop::RunFrame(world, .2f);
    CHECK(audio.GetVolume(MUSIC) == .75f);
    audio.ReleaseMusic();
    slop::RunFrame(world, .5f);
    CHECK(audio.GetVolume(MUSIC) == .75f);
    audio.SetVolume(MASTER, 0.f);
    CHECK(audio.IsPlaying());
    audio.SetVolume(MASTER, 1.f);
    audio.StopOneShots();
    CHECK(audio.IsPlaying());
    music.destruct();
    CHECK(!audio.IsPlaying());
    CHECK(audio.PlayOneShot(*clip));
    CHECK(audio.PlayOneShot(*other));
    audio.StopOneShots(clip);
    CHECK(audio.IsPlaying());
    audio.StopOneShots(other);
    CHECK(!audio.IsPlaying());
    CHECK(audio.PlayOneShot(*clip));
    for (int i = 0; i < 200 && audio.IsPlaying(); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    CHECK(!audio.IsPlaying());
    CHECK(audio.PlayOneShot(*clip));
}
