#pragma once

#include <cstdint>

namespace slop {

class VertexBuffer {
public:
    virtual ~VertexBuffer() = default;

    [[nodiscard]] virtual std::uint32_t get_size() const = 0;
};

} // namespace slop
