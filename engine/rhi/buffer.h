#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace slop {

using BufferUsage = std::uint32_t;

namespace BufferUsageFlags {
inline constexpr BufferUsage NONE = 0;
inline constexpr BufferUsage VERTEX = 1u << 0;
inline constexpr BufferUsage INDEX = 1u << 1;
inline constexpr BufferUsage COPY_SRC = 1u << 2;
inline constexpr BufferUsage COPY_DST = 1u << 3;
inline constexpr BufferUsage MAP_READ = 1u << 4;
inline constexpr BufferUsage MAP_WRITE = 1u << 5;
} // namespace BufferUsageFlags

enum class MapState { UNMAPPED, PENDING, MAPPED, FAILED };

struct BufferDesc {
    std::uint32_t Size; // Logical byte count, excluding backend padding.
    BufferUsage Usage;
};

class Buffer {
public:
    virtual ~Buffer() = default;

    [[nodiscard]] virtual std::uint32_t GetSize() const = 0;
    [[nodiscard]] virtual BufferUsage GetUsage() const = 0;

    // MAP_WRITE only. Each mapping discards old contents without affecting recorded copies.
    // The writable span expires on Unmap().
    [[nodiscard]] virtual std::span<std::byte> Map() = 0;

    // MAP_READ only. Submit the copy first, then poll after Device::ProcessEvents().
    virtual void MapAsync() = 0;
    [[nodiscard]] virtual MapState GetMapState() const = 0;
    // Available after a successful read mapping. The span expires on Unmap().
    [[nodiscard]] virtual std::span<const std::byte> GetMappedRange() const = 0;

    // Release a mapping or reset a failed read before reusing the buffer.
    virtual void Unmap() = 0;
};

} // namespace slop
