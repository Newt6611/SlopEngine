#include "engine/app/runtime_3d.h"

#include "engine/assets/asset_manager.h"
#include "engine/components/mesh_renderer.h"
#include "engine/components/scene_3d.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/pipeline.h"
#include "engine/modules/modules.h"
#include "engine/renderer/model.h"

#include <algorithm>
#include <stdexcept>

namespace slop {
flecs::entity ModelNodes::Find(std::string_view name) const {
    for (auto entity : Entities) {
        if (entity.is_alive() && entity.get<ModelNode>().Name == name)
            return entity;
    }
    return {};
}

void ExpandModel3D(flecs::entity root, const Model& model) {
    if (root.has<ModelNodes>())
        throw std::logic_error("Model already expanded");

    // Validate before creating children so a bad local transform leaves the root intact.
    const auto nodes = model.GetNodes();
    std::vector<Transform> local(nodes.size());
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        if (!local[i].SetLocalMatrix(nodes[i].LocalTransform))
            throw std::runtime_error("Invalid node transform: " + nodes[i].Name);
    }

    ModelNodes instance;
    auto add = [&](auto& self, flecs::entity parent, std::size_t index) -> void {
        const auto& node = nodes[index];
        auto child = AddChild(parent);
        child.set<ModelNode>({index, node.Name});
        child.set<Transform>(local[index]);
        if (node.MeshIndex)
            child.emplace<MeshRenderer>(model, node.MeshIndex);
        instance.Entities.push_back(child);
        for (auto next : node.Children)
            self(self, child, next);
    };
    for (auto index : model.GetRoots())
        add(add, root, index);
    root.remove<MeshRenderer>().set<ModelNodes>(std::move(instance));
}

SceneInstance StartScene3D(flecs::world& world, const SceneDefinition& scene, AssetManager& assets,
                           GameModule game, const std::filesystem::path& directory,
                           const std::map<std::string, PrefabOverrides>& overrides) {
    if (world.has<Viewport3D>())
        throw std::logic_error("A 3D scene is already running in this world");

    world.import<Physics3DModule>();
    world.import<CameraModule>();
    RegisterSceneComponents(world);
    if (game.RegisterComponents)
        game.RegisterComponents(world);
    if (game.RegisterPrefabs) {
        RegisterPrefabComponents(world);
        game.RegisterPrefabs(world);
    }

    auto instance = scene.Instantiate(world, overrides);
    auto camera = std::ranges::find_if(instance.Entities, [](flecs::entity entity) {
        return entity.has<Camera3D>() && IsSceneVisible(entity);
    });
    if (camera == instance.Entities.end())
        throw std::runtime_error("A 3D scene requires a visible Camera3D");
    camera->add<ActiveCamera>().add<Camera>();
    world.emplace<Viewport3D>();
    world.system<Camera, const Camera3D>().with<ActiveCamera>().kind<phase::BeginFrame>().each(
        [](flecs::entity entity, Camera& camera, const Camera3D& settings) {
            auto& viewport = entity.world().get_mut<Viewport3D>();
            if (viewport.Size.x > 0 && viewport.Size.y > 0) {
                camera = settings.MakeCamera(viewport.Size.x / viewport.Size.y);
                viewport.Projection = camera.GetProjectionMatrix();
            }
        });

    if (game.RegisterSystems)
        game.RegisterSystems(world);

    // Include models spawned during gameplay before RenderModule extracts this frame.
    world.system<const Model3D>()
        .without<MeshRenderer>()
        .without<ModelNodes>()
        .kind<phase::RenderExtract>()
        .each([&assets, directory](flecs::iter& it, std::size_t i, const Model3D& model) {
            if (model.Path.empty() || !IsSceneVisible(it.entity(i)))
                return;
            GuardCallback(it, [&] {
                it.entity(i).emplace<MeshRenderer>(assets.LoadModel(directory / model.Path));
            });
        });
    world.import<RenderModule>();
    if (game.OnStart)
        game.OnStart(world);
    return instance;
}
} // namespace slop
