#pragma once

#include <cstddef>
#include <functional>
#include <optional>

namespace slop {

class Model;

// The asset owner keeps the model alive while entities reference it.
struct MeshRenderer {
    std::reference_wrapper<const slop::Model> Model;
    std::optional<std::size_t> MeshIndex{};
};

} // namespace slop
