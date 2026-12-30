#include "engine/audio/audio_system.h"
#include "engine/app/project.h"
#include "engine/assets/audio_cue.h"
#include "engine/components/audio_source.h"
#include "engine/core/logger.h"
#include "engine/ecs/pipeline.h"

#include <miniaudio.h>

#include <algorithm>
#include <list>
#include <map>
#include <random>
#include <utility>

namespace slop {

struct AudioClip {
    ma_sound Sound;
};

namespace {
enum class Request { NONE, PLAY, PAUSE, STOP };

struct Voice {
    ma_sound Sound;
    const AudioClip* Clip;
    int Priority;
};

struct AudioPlayback {
    const AudioClip* Clip = nullptr;
    Request Pending = Request::NONE;
    AudioBus Bus = AudioBus::SFX;
};

void ApplyVoiceSettings(ma_sound& voice, float volume, float pitch, float pan) {
    ma_sound_set_volume(&voice, std::max(0.f, volume));
    ma_sound_set_pitch(&voice, std::max(.01f, pitch));
    ma_sound_set_pan(&voice, std::clamp(pan, -1.f, 1.f));
}

bool Playing(const ma_sound& voice) {
    return ma_sound_is_playing(&voice) && !ma_sound_at_end(&voice);
}
} // namespace

struct AudioSystem::Impl {
    ma_engine Engine;
    bool Ready = false;
    std::map<AudioBus, ma_sound_group> Groups;
    float MusicVolume = 1.f;
    float DuckGain = 1.f;
    float DuckRemaining = 0.f;

    std::map<std::filesystem::path, AudioClip> Clips;
    std::map<std::string, const AudioClip*, std::less<>> ProjectClips;
    OneShotLimits Limits;
    std::minstd_rand PitchRandom{std::random_device{}()};
    std::list<Voice> Voices;

    std::map<flecs::entity_t, ma_sound> Sources;

    // A null parent routes directly to miniaudio's master output.
    ma_sound_group* Group(AudioBus bus) {
        return bus == AudioBus::MASTER ? nullptr : &Groups.at(bus);
    }

    void ShutdownMixer() {
        for (auto& [bus, group] : Groups)
            ma_sound_group_uninit(&group);
        Groups.clear();
        ma_engine_uninit(&Engine);
    }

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
                                   Group(source.Bus), &it->second);
            if (result != MA_SUCCESS) {
                Sources.erase(it);
                log::Warn("Cannot create audio source: {}", ma_result_description(result));
                return;
            }
            playback.Bus = source.Bus;
        }

        auto* voice = &it->second;
        if (playback.Bus != source.Bus) {
            // Reconnect the existing voice without resetting its cursor.
            ma_node* parent = Group(source.Bus);
            if (!parent)
                parent = ma_engine_get_endpoint(&Engine);
            const auto result = ma_node_attach_output_bus(voice, 0, parent, 0);
            if (result == MA_SUCCESS)
                playback.Bus = source.Bus;
            else
                log::Warn("Cannot route audio source: {}", ma_result_description(result));
        }
        if (ma_sound_at_end(voice) && request != Request::PLAY) {
            Stop(id);
            return;
        }
        ma_sound_set_looping(voice, source.Loop);
        ApplyVoiceSettings(*voice, source.Volume, source.Pitch, source.Pan);
        if (request == Request::PAUSE)
            ma_sound_stop(voice);
        else if (request == Request::PLAY)
            ma_sound_start(voice);
    }

    void StopOneShots(const AudioClip* clip = nullptr) {
        Voices.remove_if([clip](Voice& voice) {
            if (clip && voice.Clip != clip)
                return false;
            ma_sound_uninit(&voice.Sound);
            return true;
        });
    }

    ~Impl() {
        for (auto& [id, voice] : Sources)
            ma_sound_uninit(&voice);
        StopOneShots();
        for (auto& [path, clip] : Clips)
            ma_sound_uninit(&clip.Sound);
        if (Ready)
            ShutdownMixer();
    }
};

AudioSystem::AudioSystem(OneShotLimits limits) : impl_(std::make_unique<Impl>()) {
    impl_->Limits = limits;
    auto result = ma_engine_init(nullptr, &impl_->Engine);
    if (result != MA_SUCCESS) {
        log::Warn("Audio unavailable: {}", ma_result_description(result));
        return;
    }
    for (auto bus : {AudioBus::MUSIC, AudioBus::SFX, AudioBus::UI}) {
        result = ma_sound_group_init(&impl_->Engine, MA_SOUND_FLAG_NO_PITCH, nullptr,
                                     &impl_->Groups[bus]);
        if (result != MA_SUCCESS) {
            impl_->Groups.erase(bus);
            log::Warn("Audio mixer unavailable: {}", ma_result_description(result));
            impl_->ShutdownMixer();
            return;
        }
    }
    impl_->Ready = true;
}

AudioSystem::~AudioSystem() = default;

void AudioSystem::Preload(const ProjectDefinition& project) {
    if (!impl_->Ready)
        return;
    for (const auto& [key, path] : project.Sounds)
        impl_->ProjectClips[key] = LoadClip(project.Assets / path);
}

const AudioClip* AudioSystem::GetClip(std::string_view name) const {
    auto it = impl_->ProjectClips.find(name);
    return it == impl_->ProjectClips.end() ? nullptr : it->second;
}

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

void AudioSystem::SetVolume(AudioBus bus, float volume) {
    if (!impl_->Ready)
        return;
    volume = std::clamp(volume, 0.f, 1.f);
    if (bus == AudioBus::MUSIC) {
        impl_->MusicVolume = volume;
        volume *= impl_->DuckGain;
    }
    if (auto* group = impl_->Group(bus))
        ma_sound_group_set_volume(group, volume);
    else
        ma_engine_set_volume(&impl_->Engine, volume);
}

float AudioSystem::GetVolume(AudioBus bus) const {
    if (!impl_->Ready)
        return 0.f;
    if (bus == AudioBus::MUSIC)
        return impl_->MusicVolume;
    if (auto* group = impl_->Group(bus))
        return ma_sound_group_get_volume(group);
    return ma_engine_get_volume(&impl_->Engine);
}

void AudioSystem::DuckMusic(float seconds) {
    impl_->DuckRemaining = std::max(impl_->DuckRemaining, seconds);
}

void AudioSystem::ReleaseMusic() { impl_->DuckRemaining = 0.f; }

void AudioSystem::Update(float delta_seconds) {
    if (!impl_->Ready || delta_seconds <= 0.f ||
        (impl_->DuckRemaining == 0.f && impl_->DuckGain == 1.f))
        return;

    // Split a frame crossing the end of a duck so even short cues work at low frame rates.
    const float duck_time = std::min(delta_seconds, impl_->DuckRemaining);
    impl_->DuckRemaining -= duck_time;
    impl_->DuckGain = std::max(.4f, impl_->DuckGain - 10.f * duck_time);
    impl_->DuckGain = std::min(1.f, impl_->DuckGain + 1.6f * (delta_seconds - duck_time));
    ma_sound_group_set_volume(impl_->Group(AudioBus::MUSIC), impl_->MusicVolume * impl_->DuckGain);
}

bool AudioSystem::PlayOneShot(const AudioCue& cue, AudioCueParams params) {
    const auto* clip = GetClip(cue.Clip);
    if (!clip || !(cue.MinPitch > 0.f && cue.MinPitch <= cue.MaxPitch))
        return false;
    float pitch = cue.MinPitch;
    if (cue.MinPitch < cue.MaxPitch)
        pitch = std::uniform_real_distribution<float>(cue.MinPitch, cue.MaxPitch)(impl_->PitchRandom);
    return PlayOneShot(*clip, {.Bus = cue.Bus,
                               .Volume = cue.Volume * params.VolumeScale,
                               .Pitch = pitch * params.PitchScale,
                               .Pan = params.Pan,
                               .DuckSeconds = cue.DuckSeconds,
                               .Priority = cue.Priority,
                               .RestartOldest = cue.RestartOldest});
}

bool AudioSystem::PlayOneShot(const AudioClip& clip, OneShotOptions options) {
    const auto& limits = impl_->Limits;
    if (!impl_->Ready || ma_sound_get_engine(&clip.Sound) != &impl_->Engine || !limits.MaxVoices ||
        !limits.MaxPerClip)
        return false;

    auto& voices = impl_->Voices;
    voices.remove_if([](Voice& voice) {
        if (!ma_sound_at_end(&voice.Sound))
            return false;
        ma_sound_uninit(&voice.Sound);
        return true;
    });

    // Oldest first. Enforce the clip limit before considering unrelated sounds.
    auto victim = voices.end();
    if (std::cmp_greater_equal(std::ranges::count(voices, &clip, &Voice::Clip),
                               limits.MaxPerClip)) {
        victim = std::ranges::find_if(voices, [&](const Voice& voice) {
            return voice.Clip == &clip &&
                   (voice.Priority < options.Priority ||
                    (options.RestartOldest && voice.Priority == options.Priority));
        });
        if (victim == voices.end())
            return false;
    } else if (voices.size() >= limits.MaxVoices) {
        victim = std::ranges::min_element(voices, {}, &Voice::Priority);
        if (victim->Priority >= options.Priority)
            return false;
    }

    auto& voice = voices.emplace_back();
    voice.Clip = &clip;
    voice.Priority = options.Priority;
    auto result = ma_sound_init_copy(&impl_->Engine, &clip.Sound, MA_SOUND_FLAG_NO_SPATIALIZATION,
                                     impl_->Group(options.Bus), &voice.Sound);
    if (result == MA_SUCCESS) {
        if (victim != voices.end()) {
            ma_sound_uninit(&victim->Sound);
            voices.erase(victim);
        }
        ApplyVoiceSettings(voice.Sound, options.Volume, options.Pitch, options.Pan);
        result = ma_sound_start(&voice.Sound);
        if (result == MA_SUCCESS) {
            DuckMusic(options.DuckSeconds);
            return true;
        }
        ma_sound_uninit(&voice.Sound);
    }
    voices.pop_back();
    log::Warn("Cannot play audio: {}", ma_result_description(result));
    return false;
}

void AudioSystem::StopOneShots(const AudioClip* clip) { impl_->StopOneShots(clip); }

bool AudioSystem::IsAvailable() const { return impl_->Ready; }

bool AudioSystem::IsPlaying() const {
    return std::ranges::any_of(impl_->Voices, Playing, &Voice::Sound) ||
           std::ranges::any_of(impl_->Sources,
                               [](const auto& entry) { return Playing(entry.second); });
}

void AudioSystem::Register(flecs::world& ecs) {
    ecs.system<>().kind<phase::Audio>().run(
        [this](flecs::iter& it) { GuardCallback(it, [&] { Update(it.delta_time()); }); });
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
