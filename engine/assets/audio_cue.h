#pragma once

#include "engine/audio/audio_bus.h"

#include <string>

namespace slop {

struct AudioCue {
    std::string Clip; // Project asset path without .wav.
    AudioBus Bus = AudioBus::SFX;
    float Volume = 1.f;
    float MinPitch = 1.f;
    float MaxPitch = 1.f;
    int Priority = 0;
    float DuckSeconds = 0.f;
    bool RestartOldest = false;
};

} // namespace slop
