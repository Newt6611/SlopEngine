#pragma once

namespace slop {

class Swapchain {
public:
    virtual ~Swapchain() = default;

    // True when the target converts linear RGB to sRGB on write.
    [[nodiscard]] virtual bool EncodesSRGB() const = 0;
};

} // namespace slop
