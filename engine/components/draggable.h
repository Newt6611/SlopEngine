#pragma once

#include <glm/vec2.hpp>

#include <functional>
#include <memory>
#include <utility>

namespace slop {

struct DragEvent {
    glm::vec2 Start;
    glm::vec2 Position;
    glm::vec2 Delta;
};

struct Draggable {
    float Threshold = 3.0f;
    bool Dragging = false;

    using Callback = std::function<void(const DragEvent&)>;
    void OnDragStart(Callback callback) { start_ = Store(std::move(callback)); }
    void OnDrag(Callback callback) { move_ = Store(std::move(callback)); }
    void OnDragEnd(Callback callback) { end_ = Store(std::move(callback)); }
    void OnDragCancel(Callback callback) { cancel_ = Store(std::move(callback)); }

private:
    friend class UIInputSystem;
    static std::shared_ptr<Callback> Store(Callback callback) {
        return callback ? std::make_shared<Callback>(std::move(callback)) : nullptr;
    }

    bool tracking_ = false;
    std::shared_ptr<Callback> start_;
    std::shared_ptr<Callback> move_;
    std::shared_ptr<Callback> end_;
    std::shared_ptr<Callback> cancel_;
};

} // namespace slop
