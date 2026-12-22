#pragma once

namespace slop {

enum class Filter { NEAREST, LINEAR };
enum class AddressMode { CLAMP_TO_EDGE, REPEAT };

struct SamplerDesc {
    slop::Filter Filter = slop::Filter::NEAREST;
    slop::AddressMode AddressMode = slop::AddressMode::CLAMP_TO_EDGE;
};

class Sampler {
public:
    virtual ~Sampler() = 0;
};

inline Sampler::~Sampler() = default;

} // namespace slop
