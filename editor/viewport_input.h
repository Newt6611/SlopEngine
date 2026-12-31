#pragma once

#include "engine/input/input.h"

#include <imgui.h>

struct SDL_Window;

namespace editor {

class ViewportInput final : public slop::Input {
public:
    ~ViewportInput() override;
    void Update(ImVec2 origin, ImVec2 size);
    void Release();

    bool GetKeyDown(slop::Key key) const override;
    bool GetKeyPressed(slop::Key key) const override;
    bool GetKeyReleased(slop::Key key) const override;
    bool GetMouseButtonDown(slop::MouseButton button) const override;
    bool GetMouseButtonPressed(slop::MouseButton button) const override;
    bool GetMouseButtonReleased(slop::MouseButton button) const override;
    glm::vec2 GetMousePosition() const override { return position_; }
    glm::vec2 GetMouseDelta() const override { return delta_; }
    glm::vec2 GetMouseWheelDelta() const override;
    bool HasMouseFocus() const override { return active_ && !captured_; }
    bool IsMouseCaptured() const override { return captured_ != nullptr; }
    void SetMouseCapture(bool enabled) override;

private:
    SDL_Window* captured_ = nullptr;
    bool active_ = false;
    bool buttons_[3]{};
    glm::vec2 position_{};
    glm::vec2 delta_{};
};

} // namespace editor
