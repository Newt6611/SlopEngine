#pragma once

#include <filesystem>
#include <memory>

namespace flecs {
struct world;
}

namespace slop {

struct AudioClip;

class AudioSystem final {
public:
    AudioSystem();
    ~AudioSystem();
    AudioSystem(const AudioSystem&) = delete;
    AudioSystem& operator=(const AudioSystem&) = delete;

    // The system owns the clips. A missing device or failed load returns nullptr.
    [[nodiscard]] const AudioClip* LoadClip(const std::filesystem::path& path);
    bool PlayOneShot(const AudioClip& clip);
    [[nodiscard]] bool IsAvailable() const;
    [[nodiscard]] bool IsPlaying() const;

private:
    friend struct AudioModule;
    void Register(flecs::world& ecs);
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace slop
