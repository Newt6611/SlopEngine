#pragma once

#include <cstdint>

namespace slop {

struct CollisionFilter2D {
    std::uint64_t Category = 1;
    std::uint64_t Mask = ~0ULL;
};

} // namespace slop
