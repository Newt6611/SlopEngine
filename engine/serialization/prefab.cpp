#include "prefab.h"
#include "slop_file.h"

#include <algorithm>
#include <stdexcept>

namespace slop {
namespace {
void Validate(flecs::entity prefab) {
    const auto& source = prefab.get<PrefabSource>();
    if (source.Validate)
        if (const auto* error = source.Validate(prefab))
            throw std::runtime_error(std::string(source.Name) + ": " + error);
}
} // namespace

std::vector<flecs::entity> RegisteredPrefabs(const flecs::world& world) {
    std::vector<flecs::entity> result;
    world.each(flecs::Prefab, [&](flecs::entity e) {
        if (e.has<PrefabSource>())
            result.push_back(e);
    });
    return result;
}

void ApplyPrefabOverrides(flecs::entity prefab, const PrefabOverrides& changes,
                          const SceneRegistry& types) {
    const auto source = prefab.get<PrefabSource>();
    if (changes.Name != source.Name)
        throw std::runtime_error("Unexpected prefab name: " + changes.Name);
    for (const auto& [name, fields] : changes.Components) {
        const auto& type = FindSceneComponent(name, types);
        auto id = type.Id(prefab.world());
        if (source.Optional && (!fields || !prefab.owns(id)) &&
            !source.Optional(prefab.world().entity(id)))
            throw std::runtime_error(changes.Name + ": cannot add or remove " + name);
        if (fields)
            type.Write(prefab, *fields);
        else
            prefab.remove(id);
    }
    Validate(prefab);
}

void LoadPrefabOverrides(flecs::entity prefab, const std::filesystem::path& assets,
                         const SceneRegistry& types) {
    const auto path = assets / prefab.get<PrefabSource>().Asset;
    if (!std::filesystem::exists(path))
        return;
    auto file = LoadSlopFile(path, nullptr, &types);
    auto* changes = std::get_if<PrefabOverrides>(&file);
    if (!changes)
        throw std::runtime_error("Expected prefab at " + path.string());
    ApplyPrefabOverrides(prefab, *changes, types);
}

PrefabOverrides CapturePrefabOverrides(flecs::entity prefab, const SceneComponents& defaults,
                                       const SceneRegistry& types) {
    Validate(prefab);
    PrefabOverrides changes{prefab.get<PrefabSource>().Name, {}};
    auto current = CaptureSceneComponents(prefab, types);
    for (const auto& [name, fields] : defaults) {
        if (!current.contains(name)) {
            changes.Components.emplace(name, std::nullopt);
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
        changes.Components.emplace(name, std::move(fields));
    return changes;
}
} // namespace slop
