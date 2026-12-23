#pragma once

#include <cstdint>

namespace slop {

enum class TextureFormat { DEPTH16_UNORM, RGBA8_UNORM, RGBA8_SRGB };

[[nodiscard]] constexpr bool IsRGBA8(TextureFormat format) {
    return format == TextureFormat::RGBA8_UNORM || format == TextureFormat::RGBA8_SRGB;
}
enum class TextureUsage { DEPTH_STENCIL_TARGET, COLOR_TARGET, SAMPLED };

struct TextureSize {
    std::uint32_t Width;
    std::uint32_t Height;
};

struct TextureDesc {
    std::uint32_t Width;
    std::uint32_t Height;
    TextureFormat Format;
    TextureUsage Usage;
};

class Texture {
public:
    virtual ~Texture() = default;

    [[nodiscard]] virtual std::uint32_t GetWidth() const = 0;
    [[nodiscard]] virtual std::uint32_t GetHeight() const = 0;
    [[nodiscard]] virtual TextureFormat GetFormat() const = 0;
    [[nodiscard]] virtual TextureUsage GetUsage() const = 0;
};

} // namespace slop
