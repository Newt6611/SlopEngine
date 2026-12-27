#include "engine/audio/audio_system.h"
#include "engine/components/audio_source.h"
#include "engine/ecs/pipeline.h"
#include "engine/modules/modules.h"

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
    flecs::world world;
    world.import<slop::AudioModule>();
    auto& audio = world.get_mut<slop::AudioSystem>();
    if (!audio.IsAvailable())
        return 77;

    // 100 ms of silence, 8 kHz mono PCM. No game assets or audible test sounds.
    constexpr char header[] = "RIFF\x44\x06\x00\x00WAVEfmt \x10\x00\x00\x00\x01\x00\x01\x00"
                              "\x40\x1f\x00\x00\x80\x3e\x00\x00\x02\x00\x10\x00"
                              "data\x40\x06\x00\x00";
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path =
        std::filesystem::temp_directory_path() / ("slop_audio_" + std::to_string(stamp) + ".wav");
    {
        std::ofstream file(path, std::ios::binary);
        file.write(header, sizeof(header) - 1);
        file << std::string(1600, '\0');
        CHECK(file.good());
    }
    const auto* clip = audio.LoadClip(path);
    std::filesystem::remove(path);
    CHECK(clip && audio.LoadClip(path) == clip);
    auto frame = [&] { slop::RunFrame(world, .01f); };
    auto source = world.entity().set<slop::AudioSource>({.Clip = clip, .Loop = true});
    frame();
    CHECK(!audio.IsPlaying());
    source.emit<slop::PlayAudio>();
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
}
