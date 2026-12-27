#include "engine/audio/audio_system.h"
#include "engine/components/audio_source.h"
#include "engine/ecs/pipeline.h"
#include "engine/modules/modules.h"

#include <chrono>
#include <cstdio>
#include <thread>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "Usage: audio_example <sound.wav>\n");
        return 1;
    }

    flecs::world world;
    world.import<slop::AudioModule>();
    auto& audio = world.get_mut<slop::AudioSystem>();
    const auto* clip = audio.LoadClip(argv[1]);
    if (!clip)
        return 1;

    auto source = world.entity().set<slop::AudioSource>({.Clip = clip});
    source.emit<slop::PlayAudio>();
    do {
        slop::RunFrame(world, 0.01f);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    } while (audio.IsPlaying());
}
