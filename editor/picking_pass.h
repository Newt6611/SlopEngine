#pragma once

#include "engine/renderer/sprite_pass.h"

#include <flecs.h>
#include <optional>
#include <vector>

namespace editor {

class PickingPass {
public:
    explicit PickingPass(slop::RenderContext& context);

    void Begin() { entries_.clear(); }
    void Cancel() { readback_.reset(); }
    void CopyPixel(slop::Device& device, slop::CommandBuffer& commands, glm::uvec2 pixel);
    void AfterSubmit();
    // No result yet is distinct from a completed click on the background.
    [[nodiscard]] std::optional<flecs::entity> Poll(const flecs::world& world);
    void Track(flecs::entity entity, std::size_t first_sprite);
    const slop::Texture& Render(slop::RenderContext& context, slop::CommandBuffer& commands,
                                const slop::SpritePass& sprites, const slop::RenderScene& scene,
                                const slop::Camera& camera, slop::TextureSize size);

    void Outline(slop::CommandBuffer& commands, const slop::Texture& color, flecs::entity selected,
                 int radius) const;

private:
    struct Entry {
        flecs::entity_t Entity;
        std::size_t First;
    };
    std::vector<Entry> entries_;
    // The draw order may change while a click is awaiting GPU readback.
    std::vector<Entry> clicked_entries_;
    std::unique_ptr<slop::GraphicsPipeline> pipeline_, outline_;
    std::unique_ptr<slop::Texture> target_;
    std::unique_ptr<slop::Buffer> readback_;
};

} // namespace editor
