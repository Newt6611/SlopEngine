#include "engine/renderer/image.h"

#include "engine/core/logger.h"

#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_WINDOWS_UTF8
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <limits>
#include <memory>
#include <span>

namespace slop {

namespace {

Image DecodeImage(const char* path, std::span<const std::byte> encoded) {
    if (!path && (encoded.empty() || encoded.size() > std::numeric_limits<int>::max())) {
        log::Fatal("Invalid embedded image size");
    }
    int width = 0;
    int height = 0;
    // Request four channels even for grayscale images and JPEGs without alpha.
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        path ? stbi_load(path, &width, &height, nullptr, STBI_rgb_alpha)
             : stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(encoded.data()),
                                     static_cast<int>(encoded.size()), &width, &height, nullptr,
                                     STBI_rgb_alpha),
        stbi_image_free);
    if (!pixels) {
        const char* reason = stbi_failure_reason();
        log::Fatal("Cannot load image {}: {}", path ? path : "in glTF",
                   reason ? reason : "unknown image error");
    }

    const auto size = static_cast<std::size_t>(width) * height * STBI_rgb_alpha;
    const auto bytes = std::as_bytes(std::span{pixels.get(), size});
    return {
        .Width = static_cast<std::uint32_t>(width),
        .Height = static_cast<std::uint32_t>(height),
        .Pixels = {bytes.begin(), bytes.end()},
    };
}

} // namespace

Image LoadImage(const std::string& path) { return DecodeImage(path.c_str(), {}); }

Image LoadImage(std::span<const std::byte> encoded) { return DecodeImage(nullptr, encoded); }

} // namespace slop
