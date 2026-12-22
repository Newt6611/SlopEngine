#pragma once

#include <cstdint>

namespace slop {

enum class TextureFormat { DEPTH16_UNORM, RGBA8_UNORM };
enum class TextureUsage { DEPTH_STENCIL_TARGET, COLOR_TARGET, SAMPLED };

struct TextureSize {
    std::uint32_t width;
    std::uint32_t height;
};

struct TextureDesc {
    std::uint32_t width;
    std::uint32_t height;
    TextureFormat format;
    TextureUsage usage;
};

class Texture {
public:
    virtual ~Texture() = default;

    [[nodiscard]] virtual std::uint32_t get_width() const = 0;
    [[nodiscard]] virtual std::uint32_t get_height() const = 0;
    [[nodiscard]] virtual TextureFormat get_format() const = 0;
    [[nodiscard]] virtual TextureUsage get_usage() const = 0;
};

} // namespace slop
