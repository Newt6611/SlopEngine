#pragma once

namespace slop {

enum class Filter { NEAREST, LINEAR };
enum class AddressMode { CLAMP_TO_EDGE, REPEAT };

struct SamplerDesc {
    Filter filter = Filter::NEAREST;
    AddressMode address_mode = AddressMode::CLAMP_TO_EDGE;
};

class Sampler {
public:
    virtual ~Sampler() = 0;
};

inline Sampler::~Sampler() = default;

} // namespace slop
