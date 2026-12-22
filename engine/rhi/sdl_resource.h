#pragma once

#include <stdexcept>

namespace slop {

class SDLDevice;

// Check both the backend and the owning device before passing handles to SDL.
template <typename native_type, typename resource_type>
[[nodiscard]] const native_type& sdl_resource(const resource_type& resource,
                                              const SDLDevice& device) {
    const auto* native = dynamic_cast<const native_type*>(&resource);
    if (!native || &native->get_device() != &device) {
        throw std::invalid_argument("Resource does not belong to this SDL device");
    }
    return *native;
}

} // namespace slop
