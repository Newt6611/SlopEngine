#pragma once

#include "engine/audio/audio_bus.h"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <string_view>

namespace flecs {
struct world;
}

namespace slop {

struct AudioClip;
struct AudioCue;
struct ProjectDefinition;

// Set on the world before importing AudioModule. Persistent AudioSources are independent.
struct OneShotLimits {
    std::size_t MaxVoices = 8;
    std::size_t MaxPerClip = 2;
};

struct OneShotOptions {
    AudioBus Bus = AudioBus::SFX;
    float Volume = 1.f;
    float Pitch = 1.f; // Playback rate multiplier, as in AudioSource.
    float Pan = 0.f;
    float DuckSeconds = 0.f;
    int Priority = 0;
    // Permit replacing an equally important instance of this clip at its per-clip limit.
    bool RestartOldest = false;
};

// Per-play adjustments leave the shared cue unchanged.
struct AudioCueParams {
    float Pan = 0.f;
    float PitchScale = 1.f;
    float VolumeScale = 1.f;
};

class AudioSystem final {
public:
    explicit AudioSystem(OneShotLimits limits = {});
    ~AudioSystem();
    AudioSystem(const AudioSystem&) = delete;
    AudioSystem& operator=(const AudioSystem&) = delete;

    void Preload(const ProjectDefinition& project);
    // Names are relative to the asset root, without the .wav extension.
    [[nodiscard]] const AudioClip* GetClip(std::string_view name) const;

    // The system owns the clips. A missing device or failed load returns nullptr.
    [[nodiscard]] const AudioClip* LoadClip(const std::filesystem::path& path);
    // Returns false when no eligible voice can be replaced or playback fails.
    bool PlayOneShot(const AudioCue& cue, AudioCueParams params = {});
    bool PlayOneShot(const AudioClip& clip, OneShotOptions options = {});
    bool PlayOneShot(const AudioClip& clip, AudioBus bus) {
        return PlayOneShot(clip, {.Bus = bus});
    }

    // Stop transient effects while leaving persistent AudioSources running.
    void StopOneShots(const AudioClip* clip = nullptr);

    // Bus volumes are linear gains in [0, 1]. Muting leaves playback running.
    void SetVolume(AudioBus bus, float volume);
    [[nodiscard]] float GetVolume(AudioBus bus) const;
    // Ducking temporarily scales MUSIC without changing the configured bus volume.
    void DuckMusic(float seconds);
    void ReleaseMusic();
    // AudioModule calls this once per frame. Standalone users advance the mixer manually.
    void Update(float delta_seconds);

    [[nodiscard]] bool IsAvailable() const;
    [[nodiscard]] bool IsPlaying() const;

private:
    friend struct AudioModule;
    void Register(flecs::world& ecs);
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace slop
