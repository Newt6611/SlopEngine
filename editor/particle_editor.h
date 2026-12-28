#pragma once
#include "document.h"

#include "engine/assets/particle_definition_2d.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/renderer/particle_system_2d.h"
#include "engine/renderer/sprite_pass.h"

namespace editor {

bool EditParticleSettings(slop::ParticleDefinition2D& p);

class ParticleEditor final : public Document {
public:
    explicit ParticleEditor(slop::RenderContext& context);
    void SetParticle(slop::ParticleDefinition2D particle);
    void Save(const std::filesystem::path& path) const override;

private:
    slop::ParticleDefinition2D Particle;
    void Hierarchy() override;
    void Inspector() override;
    void Preview(slop::RenderContext& context, slop::CommandBuffer& commands) override;

    slop::SpritePass sprites_;
    std::unique_ptr<slop::Texture> texture_;
    slop::Canvas2D canvas_{{800, 600}};
    slop::ParticleSystem2D particles_;
    float time_ = 0;
    bool playing_ = true;
    bool rebuild_ = true;
};

} // namespace editor
