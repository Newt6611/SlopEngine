#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace slop {

class TransferBuffer {
public:
    virtual ~TransferBuffer() = default;
    // Each mapping may discard previous bytes. Recorded copies keep their old storage.
    // The writable span expires on Unmap().
    [[nodiscard]] virtual std::span<std::byte> Map() = 0;
    virtual void Unmap() = 0;
    [[nodiscard]] virtual std::uint32_t GetSize() const = 0;
};

} // namespace slop
