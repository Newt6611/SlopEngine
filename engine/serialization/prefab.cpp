#include "prefab.h"
#include "engine/components/scene_2d.h"
#include "engine/modules/modules.h"
#include "slop_file.h"

#include <algorithm>
#include <stdexcept>

namespace slop {
namespace {
const PrefabSource& Source(flecs::entity root) {
    return (root.has<PrefabSource>() ? root : root.target(flecs::IsA)).get<PrefabSource>();
}

void Validate(flecs::entity prefab, bool root) {
    const auto check_path = [](const std::filesystem::path& path) {
        if (path.has_root_path() || std::ranges::find(path, "..") != path.end())
            throw std::runtime_error("Expected a project-relative asset path: " + path.string());
    };
    if (const auto* sprite = prefab.try_get<Sprite2D>())
        check_path(sprite->TexturePath);
    if (const auto* effect = prefab.try_get<SpriteEffect2D>()) {
        check_path(effect->AnimationPath);
        check_path(effect->ParticlePath);
    }
    if (auto* bar = prefab.try_get<Bar2D>(); bar && (bar->Size.x <= 0 || bar->Size.y <= 0))
        throw std::runtime_error("Bar size must be positive");
    if (auto* sprite = prefab.try_get<Sprite2D>();
        sprite && (sprite->Size.x <= 0 || sprite->Size.y <= 0))
        throw std::runtime_error("Sprite size must be positive");
    if (!root)
        return;
    const auto& source = Source(prefab);
    if (source.Validate)
        if (const auto* error = source.Validate(prefab))
            throw std::runtime_error(std::string(source.Name) + ": " + error);
}
} // namespace

void RegisterPrefabComponents(flecs::world& world) {
    struct Registered {};
    if (world.has<Registered>())
        return;
    world.import<CoreModule>();
    world.component<std::string>()
        .opaque(flecs::String)
        .serialize([](const flecs::serializer* out, const std::string* value) {
            const char* text = value->c_str();
            return out->value(flecs::String, &text);
        })
        .assign_string([](std::string* value, const char* text) { *value = text; });
    world.component<Offset2D>().member(&Offset2D::Position, "Position").add<SceneData>();
    world.component<Bar2D>()
        .member(&Bar2D::Size, "Size")
        .member(&Bar2D::Color, "Color")
        .add<SceneData>();
    world.component<Sprite2D>()
        .member(&Sprite2D::TexturePath, "TexturePath")
        .member(&Sprite2D::Size, "Size")
        .member(&Sprite2D::Color, "Color")
        .add<SceneData>();
    world.component<SpriteEffect2D>()
        .member(&SpriteEffect2D::AnimationPath, "AnimationPath")
        .member(&SpriteEffect2D::ParticlePath, "ParticlePath")
        .add<SceneData>();
    world.add<Registered>();
}

std::vector<flecs::entity> RegisteredPrefabs(const flecs::world& world) {
    std::vector<flecs::entity> result;
    world.each(flecs::Prefab, [&](flecs::entity e) {
        if (e.has<PrefabSource>())
            result.push_back(e);
    });
    return result;
}

PrefabNodes CapturePrefabNodes(flecs::entity root, const SceneRegistry& types) {
    PrefabNodes nodes;
    const auto visit = [&](auto&& self, flecs::entity e, std::string path) -> void {
        nodes.push_back({path, e, CaptureSceneComponents(e, types)});
        e.children([&](flecs::entity child) {
            if (!child.has(flecs::Prefab))
                return;
            std::string name = child.name().c_str() ? child.name().c_str() : "";
            if (name.empty() || name.contains('/'))
                throw std::runtime_error("Expected a named prefab child without '/'");
            self(self, child, path.empty() ? name : path + "/" + name);
        });
    };
    visit(visit, root, {});
    return nodes;
}

static void Apply(const PrefabNodes& nodes, const PrefabOverrides& changes,
                  const SceneRegistry& types) {
    const auto prefab = nodes.front().Entity;
    const auto source = Source(prefab);
    if (changes.Name != source.Name)
        throw std::runtime_error("Unexpected prefab name: " + changes.Name);
    const auto find = [&](std::string_view path) {
        auto node = std::ranges::find(nodes, path, &PrefabNode::Path);
        if (node == nodes.end() || path.empty())
            throw std::runtime_error("Unknown prefab child: " + std::string(path));
        return node->Entity;
    };
    const auto apply = [&](flecs::entity target, const auto& name, const auto& fields) {
        const auto& type = FindSceneComponent(name, types);
        auto id = type.Id(prefab.world());
        if ((!fields || !target.owns(id)) &&
            (target != prefab || (source.Optional && !source.Optional(prefab.world().entity(id)))))
            throw std::runtime_error(changes.Name + ": cannot add or remove " + name);
        if (fields)
            type.Write(target, *fields);
        else
            target.remove(id);
    };
    for (const auto& [name, fields] : changes.Components) {
        const auto* path = source.LegacyChild ? source.LegacyChild(name) : nullptr;
        if (path && changes.Children.contains(path) && changes.Children.at(path).contains(name))
            throw std::runtime_error("Duplicate prefab override: " + name);
        apply(path ? find(path) : prefab, name, fields);
    }
    for (const auto& [path, components] : changes.Children) {
        auto target = find(path);
        for (const auto& [name, fields] : components)
            apply(target, name, fields);
    }
    for (const auto& node : nodes)
        Validate(node.Entity, node.Path.empty());
}

void ApplyPrefabOverrides(flecs::entity prefab, const PrefabOverrides& changes,
                          const SceneRegistry& types) {
    Apply(CapturePrefabNodes(prefab, types), changes, types);
}

PrefabNodes InstantiatePrefab(flecs::entity prefab, const PrefabOverrides& changes,
                              const SceneRegistry& types, const PrefabOverrides* asset) {
    auto nodes = CapturePrefabNodes(prefab, types);
    auto instance = prefab.world().entity().is_a(prefab);
    try {
        // Flecs creates the children. Match by path, independent of table order.
        for (auto& node : nodes) {
            node.Entity =
                node.Path.empty()
                    ? instance
                    : prefab.world().entity(ecs_lookup_path_w_sep(
                          prefab.world(), instance, node.Path.c_str(), "/", nullptr, false));
            if (!node.Entity)
                throw std::runtime_error("Missing instance child: " + node.Path);
        }
        // Resolve asset defaults on this instance. Loading another scene must not
        // change the registered C++ template or earlier instances in the same world.
        if (asset) {
            Apply(nodes, *asset, types);
            for (auto& node : nodes)
                node.Defaults = CaptureSceneComponents(node.Entity, types);
        }
        Apply(nodes, changes, types);
    } catch (...) {
        instance.destruct();
        throw;
    }
    return nodes;
}

std::optional<PrefabOverrides> ReadPrefabOverrides(flecs::entity prefab,
                                                   const std::filesystem::path& assets,
                                                   const SceneRegistry& types) {
    const auto path = assets / prefab.get<PrefabSource>().Asset;
    if (!std::filesystem::exists(path))
        return std::nullopt;
    auto file = LoadSlopFile(path, nullptr, &types);
    auto* changes = std::get_if<PrefabOverrides>(&file);
    if (!changes)
        throw std::runtime_error("Expected prefab at " + path.string());
    return std::move(*changes);
}

void LoadPrefabOverrides(flecs::entity prefab, const std::filesystem::path& assets,
                         const SceneRegistry& types) {
    if (auto changes = ReadPrefabOverrides(prefab, assets, types))
        ApplyPrefabOverrides(prefab, *changes, types);
}

static ComponentOverrides Diff(const PrefabNode& node, const SceneRegistry& types) {
    Validate(node.Entity, node.Path.empty());
    const auto& defaults = node.Defaults;
    ComponentOverrides changes;
    auto current = CaptureSceneComponents(node.Entity, types);
    for (const auto& [name, fields] : defaults) {
        if (!current.contains(name)) {
            changes.emplace(name, std::nullopt);
            continue;
        }
        auto& values = current.at(name);
        std::erase_if(values,
                      [&](const auto& pair) { return fields.at(pair.first) == pair.second; });
        if (values.empty())
            current.erase(name);
    }
    // Keep newly added components even when they are empty tags.
    for (auto& [name, fields] : current)
        changes.emplace(name, std::move(fields));
    return changes;
}
PrefabOverrides CapturePrefabOverrides(const PrefabNodes& nodes, const SceneRegistry& types) {
    PrefabOverrides result{Source(nodes.at(0).Entity).Name, {}};
    for (const auto& node : nodes) {
        auto changes = Diff(node, types);
        if (node.Path.empty())
            result.Components = std::move(changes);
        else if (!changes.empty())
            result.Children.emplace(node.Path, std::move(changes));
    }
    return result;
}
} // namespace slop
