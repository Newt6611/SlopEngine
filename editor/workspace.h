#pragma once
#include "document.h"
#include "editor.h"
#include "engine/app/project.h"
#include "engine/audio/audio_system.h"
#include <optional>
#include "engine/serialization/component_registry.h"
#include <SDL3/SDL_loadso.h>
#include <memory>
#include <vector>

namespace editor {
class ImGuiLayer;

class Workspace {
public:
    explicit Workspace(slop::RenderContext& context, slop::GameModule config = {});
    void DropImage(const std::filesystem::path& path);
    void Open(const std::filesystem::path& path, bool startup = false);
    void FinishFrame() {
        if (active_)
            active_->AfterSubmit();
        if (closing_ && !closing_->Dirty)
            Close();
    }
    void Draw(ImGuiLayer& ui, slop::CommandBuffer& commands, bool close_requested);
    bool Quit = false;

private:
    slop::RenderContext& context_;
    slop::GameModule config_;
    // Flecs may call module code during world destruction. Destroy documents first.
    std::unique_ptr<SDL_SharedObject, decltype(&SDL_UnloadObject)> module_{nullptr, SDL_UnloadObject};
    std::filesystem::path project_path_;
    slop::ProjectDefinition project_;
    slop::SceneRegistry project_types_;
    std::map<std::filesystem::path, std::string> prefab_paths_;
    std::optional<slop::AudioSystem> preview_audio_;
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
    void Activate(Document* next);
    void Add(std::unique_ptr<Document> doc, const std::filesystem::path& path = {});
    void New(bool scene);
    void Save(const std::filesystem::path& path);
    void Tabs(slop::CommandBuffer& commands);
    void Close();
    void FileDialog(bool save);
};
} // namespace editor
