#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace slop {

struct Image {
    std::uint32_t width;
    std::uint32_t height;
    std::vector<std::byte> pixels; // Tightly packed RGBA8, top row first.
};

[[nodiscard]] Image load_image(const std::string& path);

} // namespace slop
