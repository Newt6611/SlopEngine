#include "engine/renderer/image.h"

#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_WINDOWS_UTF8
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <memory>
#include <span>
#include <stdexcept>

namespace slop {

Image load_image(const std::string& path) {
    int width = 0;
    int height = 0;
    // Request four channels even for grayscale images and JPEGs without alpha.
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load(path.c_str(), &width, &height, nullptr, STBI_rgb_alpha), stbi_image_free);
    if (!pixels) {
        const char* reason = stbi_failure_reason();
        throw std::runtime_error("Cannot load image " + path + ": " +
                                 (reason ? reason : "unknown image error"));
    }

    const auto size = static_cast<std::size_t>(width) * height * STBI_rgb_alpha;
    const auto bytes = std::as_bytes(std::span{pixels.get(), size});
    return {
        .width = static_cast<std::uint32_t>(width),
        .height = static_cast<std::uint32_t>(height),
        .pixels = {bytes.begin(), bytes.end()},
    };
}

} // namespace slop
