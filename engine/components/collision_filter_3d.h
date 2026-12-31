#pragma once

#include <cstdint>

namespace slop {

struct CollisionFilter3D {
    std::uint64_t Category = 1;
    std::uint64_t Mask = ~0ULL;

    bool operator==(const CollisionFilter3D&) const = default;
};

} // namespace slop
