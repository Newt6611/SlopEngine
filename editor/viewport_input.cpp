#include "viewport_input.h"

#include <SDL3/SDL.h>

#include <array>
#include <utility>

namespace editor {
namespace {
ImGuiKey KeyCode(slop::Key key) {
    constexpr std::array keys{
        ImGuiKey_W,        ImGuiKey_A,         ImGuiKey_S,         ImGuiKey_D,
        ImGuiKey_Q,        ImGuiKey_E,         ImGuiKey_R,         ImGuiKey_L,
        ImGuiKey_Enter,    ImGuiKey_Escape,    ImGuiKey_F6,        ImGuiKey_Space,
        ImGuiKey_1,        ImGuiKey_2,         ImGuiKey_3,         ImGuiKey_4,
        ImGuiKey_5,        ImGuiKey_6,         ImGuiKey_LeftArrow, ImGuiKey_RightArrow,
        ImGuiKey_F11,      ImGuiKey_Tab,       ImGuiKey_LeftShift, ImGuiKey_RightShift,
        ImGuiKey_UpArrow,  ImGuiKey_DownArrow, ImGuiKey_Backspace, ImGuiKey_Delete,
        ImGuiKey_LeftCtrl, ImGuiKey_RightCtrl, ImGuiKey_LeftSuper, ImGuiKey_RightSuper,
        ImGuiKey_B,        ImGuiKey_C,         ImGuiKey_F,         ImGuiKey_G,
        ImGuiKey_H,        ImGuiKey_I,         ImGuiKey_J,         ImGuiKey_K,
        ImGuiKey_M,        ImGuiKey_N,         ImGuiKey_O,         ImGuiKey_P,
        ImGuiKey_T,        ImGuiKey_U,         ImGuiKey_V,         ImGuiKey_X,
        ImGuiKey_Y,        ImGuiKey_Z,         ImGuiKey_7,         ImGuiKey_8,
        ImGuiKey_9,        ImGuiKey_0};
    static_assert(keys.size() == std::to_underlying(slop::Key::NUM_0) + 1);
    return keys.at(std::to_underlying(key));
}

int Button(slop::MouseButton button) {
    constexpr std::array buttons{ImGuiMouseButton_Left, ImGuiMouseButton_Middle,
                                 ImGuiMouseButton_Right};
    return buttons.at(std::to_underlying(button));
}
} // namespace

ViewportInput::~ViewportInput() { Release(); }

void ViewportInput::Release() {
    SetMouseCapture(false);
    active_ = false;
    for (auto& button : buttons_)
        button = false;
    position_ = delta_ = {};
}

void ViewportInput::Update(ImVec2 origin, ImVec2 size) {
    const auto& io = ImGui::GetIO();
    const bool hovered = ImGui::IsWindowHovered() &&
                         ImGui::IsMouseHoveringRect(origin, {origin.x + size.x, origin.y + size.y});
    if (!SDL_GetKeyboardFocus() || !ImGui::IsWindowFocused() || io.WantTextInput || io.KeyCtrl ||
        io.KeySuper || (captured_ && ImGui::IsKeyPressed(ImGuiKey_Escape)) ||
        ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) || (!captured_ && !hovered)) {
        Release();
        return;
    }

    active_ = true;
    // A drag that started in another panel must never take over the camera.
    for (int i = 0; i < 3; ++i)
        buttons_[i] = ImGui::IsMouseClicked(i) ||
                      (buttons_[i] && (ImGui::IsMouseDown(i) || ImGui::IsMouseReleased(i)));

    if (captured_) {
        SDL_GetRelativeMouseState(&delta_.x, &delta_.y);
    } else {
        position_ = {(io.MousePos.x - origin.x) * io.DisplayFramebufferScale.x,
                     (io.MousePos.y - origin.y) * io.DisplayFramebufferScale.y};
        delta_ = {io.MouseDelta.x, io.MouseDelta.y};
    }
}

bool ViewportInput::GetKeyDown(slop::Key key) const {
    return active_ && ImGui::IsKeyDown(KeyCode(key));
}
bool ViewportInput::GetKeyPressed(slop::Key key) const {
    return active_ && ImGui::IsKeyPressed(KeyCode(key), false);
}
bool ViewportInput::GetKeyReleased(slop::Key key) const {
    return active_ && ImGui::IsKeyReleased(KeyCode(key));
}
bool ViewportInput::GetMouseButtonDown(slop::MouseButton button) const {
    return buttons_[Button(button)] && ImGui::IsMouseDown(Button(button));
}
bool ViewportInput::GetMouseButtonPressed(slop::MouseButton button) const {
    return buttons_[Button(button)] && ImGui::IsMouseClicked(Button(button));
}
bool ViewportInput::GetMouseButtonReleased(slop::MouseButton button) const {
    return buttons_[Button(button)] && ImGui::IsMouseReleased(Button(button));
}
glm::vec2 ViewportInput::GetMouseWheelDelta() const {
    const auto& io = ImGui::GetIO();
    return active_ ? glm::vec2{io.MouseWheelH, io.MouseWheel} : glm::vec2{};
}
void ViewportInput::SetMouseCapture(bool enabled) {
    if (enabled == IsMouseCaptured())
        return;
    if (!enabled) {
        SDL_SetWindowRelativeMouseMode(captured_, false);
        captured_ = nullptr;
    } else if (auto* window = SDL_GetKeyboardFocus();
               active_ && window && SDL_SetWindowRelativeMouseMode(window, true)) {
        captured_ = window;
        SDL_GetRelativeMouseState(nullptr, nullptr);
    }
}
} // namespace editor
