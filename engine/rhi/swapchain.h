#pragma once

namespace slop {

class Swapchain {
public:
    virtual ~Swapchain() = 0;
};

inline Swapchain::~Swapchain() = default;

} // namespace slop
