#pragma once

#include "engine/renderer/sprite_pass.h"

#include <flecs.h>
#include <optional>
#include <span>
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

    void RenderMeshes(slop::RenderContext& context, slop::CommandBuffer& commands,
                      const slop::RenderScene& scene, std::span<const flecs::entity> owners,
                      slop::TextureSize size);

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
    void EnsureTarget(slop::Device& device, slop::TextureSize size);
    std::unique_ptr<slop::GraphicsPipeline> mesh_, mesh_two_sided_;
    std::unique_ptr<slop::Texture> target_, depth_;
    std::unique_ptr<slop::Buffer> readback_;
};

} // namespace editor
