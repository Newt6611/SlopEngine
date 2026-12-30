#pragma once

#include <cstdint>

namespace slop {

enum class TextureFormat { DEPTH16_UNORM, RGBA8_UNORM, RGBA8_SRGB, RGBA16_FLOAT, R32_UINT };

[[nodiscard]] constexpr bool IsRGBA8(TextureFormat format) {
    return format == TextureFormat::RGBA8_UNORM || format == TextureFormat::RGBA8_SRGB;
}

[[nodiscard]] constexpr bool IsColorFormat(TextureFormat format) {
    return IsRGBA8(format) || format == TextureFormat::RGBA16_FLOAT ||
           format == TextureFormat::R32_UINT;
}

using TextureUsage = std::uint32_t;

namespace TextureUsageFlags {
inline constexpr TextureUsage NONE = 0;
inline constexpr TextureUsage DEPTH_STENCIL_TARGET = 1u << 0;
inline constexpr TextureUsage COLOR_TARGET = 1u << 1;
inline constexpr TextureUsage SAMPLED = 1u << 2;
} // namespace TextureUsageFlags

[[nodiscard]] constexpr bool HasUsage(TextureUsage usage, TextureUsage required) {
    return required != TextureUsageFlags::NONE && (usage & required) == required;
}

struct TextureSize {
    std::uint32_t Width;
    std::uint32_t Height;
};

struct TextureDesc {
    std::uint32_t Width;
    std::uint32_t Height;
    TextureFormat Format;
    TextureUsage Usage;
    bool GenerateMipmaps = false; // Build the chain after uploading level zero.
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
