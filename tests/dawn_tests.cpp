#include <webgpu/webgpu_cpp.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

int main() {
    const auto instance = wgpu::CreateInstance();
    if (!instance)
        return 1;

    // Some Dawn archives override libc++ filebuf and break the exclusive
    // create mode used when saving .slop files.
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path() / ("slop_dawn_" + std::to_string(stamp));
    std::ofstream file(path, std::ios::binary | std::ios::noreplace);
    if (!file)
        return 1;
    file << "slop";
    file.close();
    return std::filesystem::remove(path) && file ? 0 : 1;
}
