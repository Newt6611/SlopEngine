#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace slop {

struct Image {
    std::uint32_t Width;
    std::uint32_t Height;
    std::vector<std::byte> Pixels; // Tightly packed RGBA8, top row first.
};

[[nodiscard]] Image LoadImage(const std::string& path);

[[nodiscard]] Image LoadImage(std::span<const std::byte> encoded);

} // namespace slop
