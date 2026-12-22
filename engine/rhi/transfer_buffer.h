#pragma once

#include <cstdint>

namespace slop {

class TransferBuffer {
public:
    virtual ~TransferBuffer() = default;
    [[nodiscard]] virtual std::uint32_t get_size() const = 0;
};

} // namespace slop
