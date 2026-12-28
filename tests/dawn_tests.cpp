#include "engine/assets/asset_manager.h"
#include "engine/core/logger.h"
#include "engine/renderer/upload_batch.h"
#include "engine/rhi/device.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>

int main() try {
    // Exercise teardown and creation again without SDL or a window.
    for (int i = 0; i < 2; ++i) {
        const auto device = slop::CreateDevice(slop::Backend::Dawn);
        const std::string_view driver = device->GetDriverName();
        if (driver.empty() || driver == "unknown")
            return 1;
#ifdef __APPLE__
        if (driver != "metal")
            return 1;
#endif
        if (!device->SupportsShaderFormat(slop::ShaderFormat::WGSL))
            return 1;
        slop::AssetManager assets(*device);
        for (const auto* shader : {"triangle", "quad"}) {
            for (auto stage : {slop::ShaderStage::VERTEX, slop::ShaderStage::FRAGMENT}) {
                if (assets.LoadShader(shader, stage).GetStage() != stage)
                    return 1;
            }
        }

        // A six-byte index copy needs padding both between uploads and at the end.
        constexpr std::uint16_t indices[] = {0, 1, 2};
        constexpr float positions[] = {0.f, 1.f, -1.f, -1.f, 1.f, -1.f};
        auto index = device->CreateIndexBuffer(sizeof(indices));
        auto vertex = device->CreateVertexBuffer(sizeof(positions));
        if (index->GetSize() != sizeof(indices) || vertex->GetSize() != sizeof(positions))
            return 1;
        slop::UploadBatch upload;
        upload.Add(std::as_bytes(std::span(indices)), *index);
        upload.Add(std::as_bytes(std::span(positions)), *vertex);
        upload.Add(std::as_bytes(std::span(indices)), *index);
        upload.Submit(*device);
    }

    // Some Dawn archives override libc++ filebuf and break the exclusive
    // create mode used when saving .slop files.
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path =
        std::filesystem::temp_directory_path() / ("slop_dawn_" + std::to_string(stamp));
    std::ofstream file(path, std::ios::binary | std::ios::noreplace);
    if (!file)
        return 1;
    file << "slop";
    file.close();
    return std::filesystem::remove(path) && file ? 0 : 1;
} catch (const slop::log::FatalError&) {
    return 1;
}
