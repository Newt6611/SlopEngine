#pragma once

#include "engine/renderer/render_pipeline.h"
#include <filesystem>

namespace editor {
class Document {
public:
    virtual ~Document() = default;
    virtual bool CanSave() const { return true; }
    virtual void Save(const std::filesystem::path& path) const = 0;
    virtual void Inspector() = 0;
    virtual void Preview(slop::RenderContext&, slop::CommandBuffer&) = 0;
    virtual void AssetSaved(const std::filesystem::path&) {}
    virtual void Deactivate() {}
    virtual void AfterSubmit() {}
    virtual void Hierarchy() {}

    std::filesystem::path Path, OpenRequested;
    std::string Title;
    bool Dirty = false;
};
} // namespace editor
