#include "workspace.h"
#include "animation_editor.h"
#include "audio_cue_preview.h"
#include "engine/serialization/slop_file.h"
#include "imgui_layer.h"
#include "particle_editor.h"
#include "prefab_editor.h"
#include "scene_editor.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace editor {
namespace fs = std::filesystem;
using namespace slop;

Workspace::Workspace(RenderContext& context, GameModule config)
    : context_(context), config_(config) {
    if (config.RegisterComponents)
        project_types_ = SceneEditor({"Scene", {}}, config).ProjectTypes();
    Browse(fs::current_path());
}

void Workspace::Browse(const fs::path& directory) {
    try {
        std::vector<fs::path> folders, files;
        for (const auto& entry :
             fs::directory_iterator(directory, fs::directory_options::skip_permission_denied)) {
            if (entry.path().filename().string().starts_with('.'))
                continue;
            std::error_code ec;
            if (entry.is_directory(ec))
                folders.push_back(entry.path());
            else if (const auto ext = entry.path().extension();
                     (ext == ".slop" || ext == ".png" || ext == ".jpg" || ext == ".jpeg") &&
                     entry.is_regular_file(ec))
                files.push_back(entry.path());
        }
        std::ranges::sort(folders);
        std::ranges::sort(files);
        directory_ = directory;
        folders_ = std::move(folders);
        files_ = std::move(files);
    } catch (const std::exception& e) {
        error_ = e.what();
    }
}

void Workspace::Assets() {
    if (!project_.Scenes.empty()) {
        ImGui::SeparatorText("Scenes");
        for (const auto& [name, path] : project_.Scenes) {
            const auto file = project_.Assets / path;
            if (ImGui::Selectable(name.c_str(), active_ && active_->Path == file))
                Open(file);
        }
        ImGui::SeparatorText("Files");
    }
    fs::path next;
    if (ImGui::Button("Up"))
        next = directory_.parent_path();
    ImGui::SameLine();
    if (ImGui::Button("Refresh"))
        next = directory_;
    ImGui::TextDisabled("%s", directory_.filename().string().c_str());
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", directory_.string().c_str());
    ImGui::Separator();
    for (const auto& folder : folders_)
        if (ImGui::Selectable((folder.filename().string() + "/").c_str()))
            next = folder;
    for (const auto& file : files_) {
        const bool slopFile = file.extension() == ".slop";
        const bool clicked =
            ImGui::Selectable(file.filename().string().c_str(), active_ && active_->Path == file);
        if (ImGui::BeginDragDropSource()) {
            auto path =
                (slopFile ? file : file.lexically_relative(fs::current_path())).generic_string();
            ImGui::SetDragDropPayload(slopFile ? "SLOP_PATH" : "TEXTURE_PATH", path.c_str(),
                                      path.size() + 1);
            ImGui::TextUnformatted(file.filename().string().c_str());
            ImGui::EndDragDropSource();
        } else if (clicked && slopFile) {
            Open(file);
            break;
        }
    }
    if (!next.empty())
        Browse(next);
}

void Workspace::Activate(Document* next) {
    if (active_ && active_ != next)
        active_->Deactivate();
    if (active_ != next && preview_audio_)
        preview_audio_->StopOneShots();
    active_ = next;
}

void Workspace::Add(std::unique_ptr<Document> doc, const fs::path& path) {
    doc->Path = path;
    doc->Title = path.empty() ? "Untitled " + std::to_string(++serial_) : path.filename().string();
    Activate(focus_ = doc.get());
    documents_.push_back(std::move(doc));
}

void Workspace::New(bool scene) {
    if (scene)
        Add(std::make_unique<SceneEditor>(SceneDefinition{"Scene", {}}, config_, project_.Assets));
    else
        Add(std::make_unique<ParticleEditor>(context_));
}

void Workspace::DropImage(const fs::path& path) {
    if (auto* animation = dynamic_cast<AnimationEditor*>(active_))
        animation->LoadPreviewImage(context_.Assets, path);
}

namespace {
bool TrustProject(const fs::path& module) {
    const SDL_MessageBoxButtonData buttons[] = {
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Cancel"},
        {0, 1, "Load module"},
    };
    const auto message = "This project runs native code. Only open projects you trust.\n" +
                         module.string();
    const SDL_MessageBoxData dialog{SDL_MESSAGEBOX_WARNING, nullptr, "Open project",
                                    message.c_str(), 2, buttons, nullptr};
    int choice = 0;
    return SDL_ShowMessageBox(&dialog, &choice) && choice == 1;
}
} // namespace

void Workspace::Open(const fs::path& path, bool startup) {
    try {
        auto file = fs::weakly_canonical(fs::absolute(path));
        for (auto& doc : documents_)
            if (doc->Path == file) {
                Activate(focus_ = doc.get());
                return;
            }
        fs::path preview_sprite;
        const auto registered = prefab_paths_.find(file);
        auto asset = registered != prefab_paths_.end() && !fs::exists(file)
                         ? SlopFile{PrefabOverrides{registered->second, {}}}
                         : LoadSlopFile(file, &preview_sprite,
                                        project_types_.empty() ? nullptr : &project_types_);
        if (registered != prefab_paths_.end() && !std::holds_alternative<PrefabOverrides>(asset))
            throw std::runtime_error("Expected prefab at " + file.string());
        if (!std::holds_alternative<SceneDefinition>(asset)) {
            for (const auto& [name, path] : project_.Scenes)
                if (project_.Assets / path == file)
                    throw std::runtime_error("Expected scene " + name + " at " + file.string());
        }
        if (auto* project = std::get_if<ProjectDefinition>(&asset)) {
            if (file == project_path_) {
                Browse(project->Assets);
                return;
            }
            if (config_.RegisterComponents)
                throw std::runtime_error("Restart the editor to switch projects.");
            for (const auto& doc : documents_)
                if (dynamic_cast<SceneEditor*>(doc.get()))
                    throw std::runtime_error("Close open scenes before loading a project.");
            if (!fs::is_directory(project->Assets))
                throw std::runtime_error("Missing asset directory: " + project->Assets.string());

            auto library = project->Module;
            library += SLOP_MODULE_SUFFIX;
            if (!startup && !TrustProject(library))
                return;
            decltype(module_) module(SDL_LoadObject(library.string().c_str()), SDL_UnloadObject);
            if (!module)
                throw std::runtime_error("Cannot load " + library.string() + ": " + SDL_GetError());
            auto symbol = SDL_LoadFunction(module.get(), "CreateGameModule");
            if (!symbol)
                throw std::runtime_error("Missing CreateGameModule in " + library.string());

            const auto create = reinterpret_cast<CreateGameModuleFn>(symbol);
            const GameModule config = create();
            if (!config.RegisterComponents)
                throw std::runtime_error("Game module must provide RegisterComponents: " + library.string());
            auto scene = std::make_unique<SceneEditor>(SceneDefinition{project->Name, {}}, config,
                                                       project->Assets);
            std::map<fs::path, std::string> paths;
            for (auto prefab : scene->Prefabs()) {
                auto source = prefab.get<PrefabSource>();
                paths.emplace(fs::weakly_canonical(project->Assets / source.Asset), source.Name);
            }
            prefab_paths_ = std::move(paths);
            project_types_ = scene->ProjectTypes();
            module_ = std::move(module);
            config_ = config;
            project_path_ = file;
            project_ = std::move(*project);
            Browse(project_.Assets);
            if (project_.StartupScene)
                Open(project_.Assets / project_.Scenes.at(*project_.StartupScene));
            else
                Add(std::move(scene));
            return;
        }
        if (auto* changes = std::get_if<PrefabOverrides>(&asset)) {
            if (registered == prefab_paths_.end() || registered->second != changes->Name)
                throw std::runtime_error("Open the matching project and registered prefab path.");
            Add(std::make_unique<PrefabEditor>(*changes, config_, project_.Assets), file);
            return;
        }
        if (auto* scene = std::get_if<SceneDefinition>(&asset)) {
            const bool startup_scene =
                project_.StartupScene &&
                project_.Assets / project_.Scenes.at(*project_.StartupScene) == file;
            Add(std::make_unique<SceneEditor>(std::move(*scene), config_, project_.Assets,
                                              startup_scene ? &project_ : nullptr),
                file);
        } else if (auto* definition = std::get_if<ParticleDefinition2D>(&asset)) {
            auto particle = std::make_unique<ParticleEditor>(context_);
            particle->SetParticle(std::move(*definition));
            Add(std::move(particle), file);
        } else if (auto* cue = std::get_if<AudioCue>(&asset)) {
            Add(std::make_unique<AudioCuePreview>(std::move(*cue), project_, preview_audio_), file);
        } else {
            auto animation = std::make_unique<AnimationEditor>(std::get<AnimationClip>(asset), config_);
            if (!preview_sprite.empty())
                animation->LoadPreviewImage(context_.Assets, preview_sprite, true);
            Add(std::move(animation), file);
        }
        if (file.parent_path() != directory_)
            Browse(file.parent_path());
    } catch (const std::exception& e) {
        error_ = e.what();
    }
}

void Workspace::Save(const fs::path& path) {
    const auto file = fs::weakly_canonical(fs::absolute(path));
    if (file != active_->Path && (prefab_paths_.contains(file) || dynamic_cast<PrefabEditor*>(active_)))
        throw std::runtime_error("Prefab paths are defined by the project.");
    if (file == project_path_)
        throw std::runtime_error("Choose a scene filename other than the project file.");
    if (file.extension() != ".slop")
        throw std::runtime_error("Use a .slop filename.");
    for (auto& doc : documents_)
        if (doc.get() != active_ && doc->Path == file)
            throw std::runtime_error("File is already open in another tab.");
    active_->Save(file);
    for (auto& doc : documents_)
        if (doc.get() != active_)
            doc->AssetSaved(file);
    active_->Path = file;
    active_->Title = file.filename().string();
    active_->Dirty = false;
    Browse(file.parent_path());
}

void Workspace::Close() {
    if (active_ == closing_)
        Activate(nullptr);
    std::erase_if(documents_, [&](auto& doc) { return doc.get() == closing_; });
    closing_ = nullptr;
    if (!active_ && !documents_.empty())
        Activate(documents_.back().get());
    focus_ = active_;
}

void Workspace::Tabs(CommandBuffer& commands) {
    if (documents_.empty()) {
        ImGui::Dummy({0.f, 40.f});
        ImGui::SeparatorText("Slop Editor");
        ImGui::TextDisabled("Create a document or open a .slop asset.");
        ImGui::Spacing();
        if (ImGui::Button("New scene", {130, 36}))
            New(true);
        ImGui::SameLine();
        if (ImGui::Button("New particle", {130, 36}))
            New(false);
        ImGui::SameLine();
        if (ImGui::Button("Open...", {100, 36}))
            open_ = true;
        return;
    }
    if (!ImGui::BeginTabBar("Documents",
                            ImGuiTabBarFlags_Reorderable | ImGuiTabBarFlags_FittingPolicyScroll))
        return;
    for (auto& doc : documents_) {
        bool keep = true;
        ImGuiTabItemFlags flags =
            doc->Dirty ? ImGuiTabItemFlags_UnsavedDocument : ImGuiTabItemFlags_None;
        if (doc.get() == focus_)
            flags |= ImGuiTabItemFlags_SetSelected;
        auto label = doc->Title + "###doc" + std::to_string(reinterpret_cast<uintptr_t>(doc.get()));
        bool selected = ImGui::BeginTabItem(label.c_str(), &keep, flags);
        if (ImGui::IsItemHovered() && !doc->Path.empty())
            ImGui::SetTooltip("%s", doc->Path.string().c_str());
        if (!keep)
            closing_ = doc.get();
        if (selected) {
            if (!focus_ || focus_ == doc.get()) {
                Activate(doc.get());
                focus_ = nullptr;
                doc->Preview(context_, commands);
            }
            ImGui::EndTabItem();
        }
    }
    ImGui::EndTabBar();
}

void Workspace::FileDialog(bool save) {
    const char* title = save ? "Save as" : "Open asset";
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    ImGui::TextUnformatted("Path to .slop file");
    if (ImGui::IsWindowAppearing())
        ImGui::SetKeyboardFocusHere();
    ImGui::SetNextItemWidth(500);
    const bool enter =
        ImGui::InputText("##path", &typed_path_, ImGuiInputTextFlags_EnterReturnsTrue);
    std::error_code ec;
    const bool overwrite =
        save && typed_path_ != active_->Path.string() && fs::exists(typed_path_, ec);
    if (overwrite)
        ImGui::TextUnformatted("An existing file will be replaced.");
    if (!error_.empty())
        ImGui::TextWrapped("%s", error_.c_str());
    if (ImGui::Button(save ? (overwrite ? "Replace" : "Save") : "Open") || (enter && !overwrite)) {
        error_.clear();
        try {
            if (save)
                Save(typed_path_);
            else
                Open(typed_path_);
            if (error_.empty())
                ImGui::CloseCurrentPopup();
        } catch (const std::exception& e) {
            error_ = e.what();
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        error_.clear();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void Workspace::Draw(ImGuiLayer& ui, CommandBuffer& commands, bool close_requested) {
    bool save = false, reset = false;
    if (ImGui::BeginMainMenuBar()) {
        ImGui::TextUnformatted("SLOP");
        if (!project_.Name.empty())
            ImGui::TextDisabled("/ %s", project_.Name.c_str());
        ImGui::Separator();
        if (ImGui::BeginMenu("File")) {
            if (ImGui::BeginMenu("New")) {
                if (ImGui::MenuItem("Scene"))
                    New(true);
                if (ImGui::MenuItem("Particle 2D"))
                    New(false);
                ImGui::EndMenu();
            }
            open_ = ImGui::MenuItem("Open...");
            save = ImGui::MenuItem("Save", nullptr, false, active_ && active_->CanSave());
            save_as_ = ImGui::MenuItem("Save as...", nullptr, false,
                                       active_ && active_->CanSave() && !dynamic_cast<PrefabEditor*>(active_));
            if (ImGui::MenuItem("Close tab", nullptr, false, active_))
                closing_ = active_;
            ImGui::Separator();
            close_requested |= ImGui::MenuItem("Quit");
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Edit")) {
            auto* scene = dynamic_cast<SceneEditor*>(active_);
            const char* shortcut = ImGui::GetIO().ConfigMacOSXBehaviors ? "Cmd+Z" : "Ctrl+Z";
            if (ImGui::MenuItem("Undo Transform", shortcut, false, scene && scene->CanUndoTransform()))
                scene->UndoTransform();
            ImGui::EndMenu();
        }
        if (!prefab_paths_.empty() && ImGui::BeginMenu("Prefabs")) {
            for (const auto& [file, name] : prefab_paths_)
                if (ImGui::MenuItem(name.c_str()))
                    Open(file);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Window")) {
            ImGui::MenuItem("Performance", "F3", &ui.ShowPerformance);
            reset = ImGui::MenuItem("Reset layout");
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }
    ui.DockSpace(reset);
    if (!ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
        if (!ImGui::GetIO().WantTextInput && !ImGui::IsAnyItemActive() &&
            ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Z)) {
            if (auto* scene = dynamic_cast<SceneEditor*>(active_))
                scene->UndoTransform();
        }
        open_ |= ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_O);
        if (active_) {
            if (active_->CanSave()) {
                save |= ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S);
                save_as_ |= ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_S);
            }
            if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_W))
                closing_ = active_;
        }
    }

    if (ImGui::Begin("Assets"))
        Assets();
    ImGui::End();
    if (ImGui::Begin("Workspace"))
        Tabs(commands);
    ImGui::End();
    if (ImGui::Begin("Hierarchy")) {
        if (active_) {
            ImGui::PushID(active_);
            active_->Hierarchy();
            ImGui::PopID();
        } else
            ImGui::TextDisabled("No scene selected");
    }
    ImGui::End();
    if (ImGui::Begin("Inspector")) {
        if (active_) {
            ImGui::PushID(active_);
            active_->Inspector();
            ImGui::PopID();
        } else
            ImGui::TextDisabled("No selection");
    }
    ImGui::End();

    if (active_ && !active_->OpenRequested.empty())
        Open(std::exchange(active_->OpenRequested, {}));

    if (save && active_ && active_->CanSave()) {
        if (active_->Path.empty())
            save_as_ = true;
        else
            try {
                Save(active_->Path);
            } catch (const std::exception& e) {
                error_ = e.what();
            }
    }
    if (open_ || (save_as_ && active_ && active_->CanSave())) {
        typed_path_ = open_ ? directory_.string() + "/"
                            : (active_->Path.empty() ? (directory_ / (active_->Title + ".slop"))
                                                     : active_->Path)
                                  .string();
        ImGui::OpenPopup(open_ ? "Open asset" : "Save as");
        open_ = save_as_ = false;
    }
    FileDialog(false);
    FileDialog(true);
    if (close_requested) {
        closing_ = nullptr;
        if (std::ranges::any_of(documents_, [](const auto& doc) { return doc->Dirty; }))
            ImGui::OpenPopup("Unsaved changes");
        else
            Quit = true;
    }
    if (closing_ && closing_->Dirty && !ImGui::IsPopupOpen("Unsaved changes"))
        ImGui::OpenPopup("Unsaved changes");
    if (ImGui::BeginPopupModal("Unsaved changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        if (closing_)
            ImGui::Text("Discard edits to %s?", closing_->Title.c_str());
        else
            ImGui::TextUnformatted("Discard all unsaved edits and quit?");
        if (ImGui::Button("Cancel")) {
            closing_ = nullptr;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Discard")) {
            if (!closing_)
                Quit = true;
            else
                closing_->Dirty = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    if (!error_.empty() && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup))
        ImGui::OpenPopup("Asset error");
    if (ImGui::BeginPopupModal("Asset error", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextWrapped("%s", error_.c_str());
        if (ImGui::Button("OK")) {
            error_.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}
} // namespace editor
