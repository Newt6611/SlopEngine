#pragma once

#include <functional>

namespace slop {

class Model;

// The asset owner keeps the model alive while entities reference it.
struct MeshRenderer {
    std::reference_wrapper<const slop::Model> Model;
};

} // namespace slop
