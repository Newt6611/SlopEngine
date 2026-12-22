#pragma once

#include <cstdint>

namespace slop {

class IndexBuffer {
public:
    virtual ~IndexBuffer() = default;

    [[nodiscard]] virtual std::uint32_t get_size() const = 0;
};

} // namespace slop
