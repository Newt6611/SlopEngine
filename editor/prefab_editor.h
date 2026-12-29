#pragma once

#include "document.h"
#include "editor.h"
#include "engine/serialization/prefab.h"

namespace editor {
class PrefabEditor final : public Document {
public:
    PrefabEditor(const slop::PrefabOverrides& changes, slop::EditorConfig config);
    void Save(const std::filesystem::path& path) const override;
    void Hierarchy() override;
    void Inspector() override;
    void Preview(slop::RenderContext&, slop::CommandBuffer&) override;

private:
    flecs::world world_;
    flecs::entity prefab_;
    slop::SceneRegistry types_;
    slop::SceneComponents defaults_;
};
} // namespace editor
