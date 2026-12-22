#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace slop {

class TransferBuffer {
public:
    virtual ~TransferBuffer() = default;
    // Only write before recording copies. The span expires on unmap().
    [[nodiscard]] virtual std::span<std::byte> map() = 0;
    virtual void unmap() = 0;
    [[nodiscard]] virtual std::uint32_t get_size() const = 0;
};

} // namespace slop
