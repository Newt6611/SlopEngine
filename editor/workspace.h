#pragma once
#include "document.h"
#include <vector>

namespace editor {
class ImGuiLayer;

class Workspace {
public:
    explicit Workspace(slop::RenderContext& context);
    void DropImage(const std::filesystem::path& path);
    void Open(const std::filesystem::path& path);
    void FinishFrame() {
        if (closing_ && !closing_->Dirty)
            Close();
    }
    void Draw(ImGuiLayer& ui, slop::CommandBuffer& commands, bool close_requested);
    bool Quit = false;

private:
    slop::RenderContext& context_;
    std::vector<std::unique_ptr<Document>> documents_;
    Document* active_ = nullptr;
    Document* focus_ = nullptr;
    Document* closing_ = nullptr;
    int serial_ = 0;
    std::filesystem::path directory_;
    std::vector<std::filesystem::path> folders_, files_;
    std::string typed_path_, error_;
    bool open_ = false, save_as_ = false;

    void Browse(const std::filesystem::path& directory);
    void Assets();
    void Add(std::unique_ptr<Document> doc, const std::filesystem::path& path = {});
    void New(bool scene);
    void Save(const std::filesystem::path& path);
    void Tabs(slop::CommandBuffer& commands);
    void Close();
    void FileDialog(bool save);
};
} // namespace editor
