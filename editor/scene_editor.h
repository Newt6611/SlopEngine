#pragma once

#include "document.h"
#include "engine/serialization/slop_file.h"
#include <flecs.h>

namespace editor {
class SceneEditor final : public Document {
public:
    explicit SceneEditor(const slop::SceneDefinition& scene);
    void Save(const std::filesystem::path& path) const override;
    void Hierarchy() override;
    void Inspector() override;
    void Preview(slop::RenderContext&, slop::CommandBuffer&) override;

private:
    flecs::world world_;
    std::vector<flecs::entity> entities_;
    flecs::entity selected_;
    std::string name_;
    int next_id_ = 1;
    float zoom_ = 54;
    void Tree(flecs::entity entity);
};
} // namespace editor
