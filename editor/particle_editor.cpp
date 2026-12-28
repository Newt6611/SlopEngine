#include "particle_editor.h"
#include "engine/serialization/particle_serializer.h"

#include "engine/rhi/device.h"
#include "engine/rhi/sdl_texture.h"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace editor {
using namespace slop;

ParticleEditor::ParticleEditor(RenderContext& context) {
    sprites_.Init(context, TextureFormat::RGBA8_UNORM);
    Particle.Name = "Firework";
    Particle.Loop = true;
}

void ParticleEditor::SetParticle(ParticleDefinition2D particle) {
    Particle = std::move(particle);
    time_ = 0;
    playing_ = rebuild_ = true;
    Dirty = false;
}

void ParticleEditor::Hierarchy() {
    ImGui::TextDisabled("Particle 2D");
    ImGui::TextWrapped("%s", Particle.Name.c_str());
}

bool EditParticleSettings(ParticleDefinition2D& p) {
    ImGui::PushItemWidth(-98.f);
    bool changed = ImGui::InputText("Name", &p.Name);
    constexpr auto clamp = ImGuiSliderFlags_AlwaysClamp;
    ImGui::SeparatorText("Emission");
    changed |= ImGui::DragInt("Count", &p.Count, 1, 0, 100000, "%d", clamp);
    changed |= ImGui::DragFloat("Duration", &p.Duration, .01f, .01f, 600, "%.2f s", clamp);
    changed |= ImGui::SliderFloat("Arc", &p.Angle, 0, 360, "%.0f deg", clamp);
    ImGui::SeparatorText("Motion");
    changed |= ImGui::DragFloatRange2("Speed", &p.MinVelocity, &p.MaxVelocity, 1, 0, 10000, "%.1f",
                                      "%.1f", clamp);
    changed |= ImGui::DragFloat2("Gravity", &p.Gravity.x, 1, 0, 0, "%.1f");
    changed |= ImGui::DragFloat("Drag", &p.Drag, .01f, 0, 100, "%.2f", clamp);
    ImGui::SeparatorText("Appearance");
    changed |= ImGui::DragFloat("Start size", &p.StartSize, .1f, 0, 1000, "%.1f", clamp);
    changed |= ImGui::DragFloat("End size", &p.EndSize, .1f, 0, 1000, "%.1f", clamp);
    constexpr auto color = ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR;
    changed |= ImGui::ColorEdit4("Start color", &p.StartColor.x, color);
    changed |= ImGui::ColorEdit4("End color", &p.EndColor.x, color);
    ImGui::PopItemWidth();
    return changed;
}

void ParticleEditor::Inspector() {
    if (EditParticleSettings(Particle)) {
        Dirty = rebuild_ = true;
        if (time_ >= Particle.Duration) {
            time_ = 0;
            playing_ = true;
        }
    }
}

void ParticleEditor::Preview(RenderContext& context, CommandBuffer& commands) {
    if (ImGui::Button(playing_ ? "Pause" : "Play")) {
        playing_ = !playing_;
        if (time_ >= Particle.Duration) {
            time_ = 0;
            rebuild_ = true;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Restart")) {
        time_ = 0;
        playing_ = rebuild_ = true;
    }
    ImGui::SameLine();
    Dirty |= ImGui::Checkbox("Loop", &Particle.Loop);
    ImGui::SameLine();
    ImGui::TextDisabled("  %.2f / %.2f s", time_, Particle.Duration);

    if (Particle.Count > 100000) {
        ImGui::TextWrapped("Preview limited to 100,000 particles. Lower Count to resume.");
        return;
    }
    const auto available = ImGui::GetContentRegionAvail();
    const float height = available.y - ImGui::GetFrameHeightWithSpacing();
    if (height <= 1 || available.x <= 1)
        return;
    const auto scale = ImGui::GetIO().DisplayFramebufferScale;
    const auto width_px = std::max(1u, unsigned(available.x * scale.x));
    const auto height_px = std::max(1u, unsigned(height * scale.y));
    if (!texture_ || texture_->GetWidth() != width_px || texture_->GetHeight() != height_px) {
        texture_ = context.Device.CreateTexture(
            {width_px, height_px, TextureFormat::RGBA8_UNORM,
             TextureUsageFlags::COLOR_TARGET | TextureUsageFlags::SAMPLED});
    }
    const auto* native = static_cast<SDLTexture*>(texture_.get())->GetNativeTexture();
    ImGui::Image(reinterpret_cast<ImTextureID>(native), {available.x, height});
    ImGui::SetNextItemWidth(-1.f);
    if (ImGui::SliderFloat("##Timeline", &time_, 0, Particle.Duration, "%.2f s",
                           ImGuiSliderFlags_AlwaysClamp)) {
        playing_ = false;
        rebuild_ = true;
    }
    if (playing_) {
        time_ += ImGui::GetIO().DeltaTime;
        if (time_ >= Particle.Duration) {
            playing_ = Particle.Loop;
            time_ = playing_ ? std::fmod(time_, Particle.Duration) : Particle.Duration;
            rebuild_ = true;
        }
    }

    canvas_.Begin({int(width_px), int(height_px)});
    if (rebuild_) {
        particles_.Clear();
        particles_.Emit(Particle, canvas_.GetLogicalSize() * 0.5f, 0);
        rebuild_ = false;
    }
    particles_.Draw(canvas_, time_);
    sprites_.Render(context, commands, canvas_.GetScene(), canvas_.GetCamera(),
                    {.Texture = texture_.get(), .ClearColor = {.003f, .006f, .018f, 1.f}});
}

void ParticleEditor::Save(const std::filesystem::path& path) const {
    SaveParticle2D(path, Particle);
}
} // namespace editor
