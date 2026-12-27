#include "engine/audio/audio_system.h"
#include "engine/components/audio_source.h"
#include "engine/core/logger.h"
#include "engine/ecs/pipeline.h"

#include <miniaudio.h>

#include <algorithm>
#include <list>
#include <map>
#include <utility>

namespace slop {

struct AudioClip {
    ma_sound Sound;
};

namespace {
enum class Request { NONE, PLAY, PAUSE, STOP };

struct AudioPlayback {
    const AudioClip* Clip = nullptr;
    Request Pending = Request::NONE;
};

bool Playing(const ma_sound& voice) {
    return ma_sound_is_playing(&voice) && !ma_sound_at_end(&voice);
}
} // namespace

struct AudioSystem::Impl {
    ma_engine Engine;
    bool Ready = false;
    std::map<std::filesystem::path, AudioClip> Clips;
    std::list<ma_sound> Voices;

    std::map<flecs::entity_t, ma_sound> Sources;

    void Stop(flecs::entity_t id) {
        if (auto it = Sources.find(id); it != Sources.end()) {
            ma_sound_uninit(&it->second);
            Sources.erase(it);
        }
    }

    void Update(flecs::entity_t id, const AudioSource& source, AudioPlayback& playback) {
        auto request = std::exchange(playback.Pending, Request::NONE);
        if (playback.Clip != source.Clip) {
            Stop(id);
            playback.Clip = source.Clip;
            if (source.PlayOnAwake && request == Request::NONE)
                request = Request::PLAY;
        }
        if (request == Request::STOP || !source.Clip) {
            Stop(id);
            return;
        }
        auto it = Sources.find(id);
        if (it == Sources.end()) {
            if (request != Request::PLAY || !Ready ||
                ma_sound_get_engine(&source.Clip->Sound) != &Engine)
                return;
            it = Sources.try_emplace(id).first;
            const auto result =
                ma_sound_init_copy(&Engine, &source.Clip->Sound, MA_SOUND_FLAG_NO_SPATIALIZATION,
                                   nullptr, &it->second);
            if (result != MA_SUCCESS) {
                Sources.erase(it);
                log::Warn("Cannot create audio source: {}", ma_result_description(result));
                return;
            }
        }

        auto* voice = &it->second;
        if (ma_sound_at_end(voice) && request != Request::PLAY) {
            Stop(id);
            return;
        }
        ma_sound_set_looping(voice, source.Loop);
        ma_sound_set_volume(voice, std::max(0.f, source.Volume));
        ma_sound_set_pitch(voice, std::max(.01f, source.Pitch));
        ma_sound_set_pan(voice, std::clamp(source.Pan, -1.f, 1.f));
        if (request == Request::PAUSE)
            ma_sound_stop(voice);
        else if (request == Request::PLAY)
            ma_sound_start(voice);
    }

    ~Impl() {
        for (auto& [id, voice] : Sources)
            ma_sound_uninit(&voice);
        for (auto& voice : Voices)
            ma_sound_uninit(&voice);
        for (auto& [path, clip] : Clips)
            ma_sound_uninit(&clip.Sound);
        if (Ready)
            ma_engine_uninit(&Engine);
    }
};

AudioSystem::AudioSystem() : impl_(std::make_unique<Impl>()) {
    const auto result = ma_engine_init(nullptr, &impl_->Engine);
    impl_->Ready = result == MA_SUCCESS;
    if (!impl_->Ready) {
        log::Warn("Audio unavailable: {}", ma_result_description(result));
    }
}

AudioSystem::~AudioSystem() = default;

const AudioClip* AudioSystem::LoadClip(const std::filesystem::path& path) {
    if (!impl_->Ready)
        return nullptr;
    auto [it, inserted] =
        impl_->Clips.try_emplace(std::filesystem::absolute(path).lexically_normal());
    auto& clip = it->second;
    if (!inserted)
        return &clip;

    // Decode once. Only playback copies are attached to the output.
    constexpr auto flags = MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_NO_DEFAULT_ATTACHMENT;
#ifdef _WIN32
    const auto result = ma_sound_init_from_file_w(&impl_->Engine, it->first.c_str(), flags, nullptr,
                                                  nullptr, &clip.Sound);
#else
    const auto result = ma_sound_init_from_file(&impl_->Engine, it->first.c_str(), flags, nullptr,
                                                nullptr, &clip.Sound);
#endif
    if (result != MA_SUCCESS) {
        impl_->Clips.erase(it);
        log::Warn("Cannot load audio '{}': {}", path.string(), ma_result_description(result));
        return nullptr;
    }
    return &clip;
}

bool AudioSystem::PlayOneShot(const AudioClip& clip) {
    if (!impl_->Ready || ma_sound_get_engine(&clip.Sound) != &impl_->Engine)
        return false;

    // Each voice needs a stable address and an independent playback cursor.
    impl_->Voices.remove_if([](ma_sound& voice) {
        if (!ma_sound_at_end(&voice))
            return false;
        ma_sound_uninit(&voice);
        return true;
    });
    auto& voice = impl_->Voices.emplace_back();
    auto result = ma_sound_init_copy(&impl_->Engine, &clip.Sound, MA_SOUND_FLAG_NO_SPATIALIZATION,
                                     nullptr, &voice);
    if (result == MA_SUCCESS) {
        result = ma_sound_start(&voice);
        if (result == MA_SUCCESS)
            return true;
        ma_sound_uninit(&voice);
    }
    impl_->Voices.pop_back();
    log::Warn("Cannot play audio: {}", ma_result_description(result));
    return false;
}

bool AudioSystem::IsAvailable() const { return impl_->Ready; }

bool AudioSystem::IsPlaying() const {
    return std::ranges::any_of(impl_->Voices, Playing) ||
           std::ranges::any_of(impl_->Sources,
                               [](const auto& entry) { return Playing(entry.second); });
}

void AudioSystem::Register(flecs::world& ecs) {
    ecs.component<AudioSource>().add(flecs::With, ecs.component<AudioPlayback>());
    ecs.observer<AudioPlayback>()
        .with<AudioSource>()
        .with(flecs::Any)
        .event<PlayAudio>()
        .each([](AudioPlayback& playback) { playback.Pending = Request::PLAY; });
    ecs.observer<AudioPlayback>()
        .with<AudioSource>()
        .with(flecs::Any)
        .event<PauseAudio>()
        .each([](AudioPlayback& playback) { playback.Pending = Request::PAUSE; });
    ecs.observer<AudioPlayback>()
        .with<AudioSource>()
        .with(flecs::Any)
        .event<StopAudio>()
        .each([](AudioPlayback& playback) { playback.Pending = Request::STOP; });
    ecs.observer<const AudioSource, AudioPlayback>()
        .event(flecs::OnRemove)
        .each([](flecs::entity entity, const AudioSource&, AudioPlayback& playback) {
            playback = {};
            auto world = entity.world().get_world();
            if (!ecs_is_fini(world.c_ptr()))
                world.get_mut<AudioSystem>().impl_->Stop(entity.id());
        });
    ecs.system<const AudioSource, AudioPlayback>().kind<phase::Audio>().each(
        [this](flecs::iter& it, std::size_t row, const AudioSource& source,
               AudioPlayback& playback) {
            GuardCallback(it, [&] { impl_->Update(it.entity(row).id(), source, playback); });
        });
}

} // namespace slop
