#pragma once

#include "engine/renderer/sprite_pass.h"

#include <flecs.h>
#include <vector>

namespace editor {

class PickingPass {
public:
    explicit PickingPass(slop::RenderContext& context);

    void Begin() { entries_.clear(); }
    void Track(flecs::entity entity, std::size_t first_sprite);
    const slop::Texture& Render(slop::RenderContext& context, slop::CommandBuffer& commands,
                                const slop::SpritePass& sprites, const slop::RenderScene& scene,
                                const slop::Camera& camera, slop::TextureSize size);

    // IDs belong to this capture until the next Begin(). Zero is the background.
    [[nodiscard]] flecs::entity Resolve(const flecs::world& world, std::uint32_t id) const;

private:
    struct Entry {
        flecs::entity_t Entity;
        std::size_t First;
    };
    std::vector<Entry> entries_;
    std::unique_ptr<slop::GraphicsPipeline> pipeline_;
    std::unique_ptr<slop::Texture> target_;
};

} // namespace editor
