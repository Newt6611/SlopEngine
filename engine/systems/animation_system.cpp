#include "engine/systems/animation_system.h"

#include "engine/assets/animation_clip.h"
#include "engine/components/animation_player.h"
#include "engine/core/logger.h"
#include "engine/ecs/pipeline.h"

namespace slop {
namespace {
flecs::entity ResolveTarget(flecs::entity target, std::string_view path) {
    const auto world = target.world();
    while (!path.empty()) {
        const auto slash = path.find('/');
        const std::string name(path.substr(0, slash));
        const auto child = ecs_lookup_child(world, target, name.c_str());
        if (name.empty() || !child)
            return {};
        target = world.entity(child);
        if (slash == std::string_view::npos)
            break;
        path.remove_prefix(slash + 1);
    }
    return target;
}

flecs::entity_t EventType(const flecs::world& world, const std::string& name) {
    flecs::entity_t result = 0;
    bool ambiguous = false;
    world.each(world.id<AnimationEventTag>(), [&](flecs::entity type) {
        const auto* short_name = ecs_get_name(world, type);
        if (short_name && (name == short_name || name == type.path("::", "").c_str())) {
            ambiguous |= result != 0;
            result = type.id();
        }
    });
    if (ambiguous)
        log::Fatal("Ambiguous animation event '{}', use its qualified name", name);
    if (!result)
        log::Fatal("Unregistered animation event '{}'", name);
    return result;
}

std::shared_ptr<const void> MakePayload(const ecs_world_t* world, flecs::entity_t type,
                                       const AnimationEvent& event) {
    if (ecs_id_is_tag(world, type)) {
        if (!event.Data.empty())
            log::Fatal("Animation event '{}' takes no data", event.Type);
        return {};
    }
    // Flecs constructs the real C++ type, including defaults and nontrivial fields.
    auto value = ecs_value_new(world, type);
    std::shared_ptr<const void> payload(value.ptr, [world, value](const void*) mutable {
        ecs_value_fini(world, &value);
    });
    if (!event.Data.empty()) {
        if (!ecs_has(world, type, EcsStruct))
            log::Fatal("Missing reflection for animation event '{}'", event.Type);
        auto cursor = ecs_meta_cursor(world, type, value.ptr);
        if (ecs_meta_push(&cursor))
            log::Fatal("Cannot bind animation event '{}'", event.Type);
        for (const auto& [field, text] : event.Data) {
            if (ecs_meta_try_member(&cursor, field.c_str()) ||
                ecs_meta_set_string(&cursor, text.c_str()))
                log::Fatal("Invalid animation event field '{}.{}'", event.Type, field);
        }
        ecs_meta_pop(&cursor);
    }
    return payload;
}
} // namespace

void AnimationSystem::Dispatch(flecs::entity root, const AnimationPlayer& player, double from,
                               double to) {
    const auto& events = player.current_->Events;
    for (std::size_t i = 0; i < events.size(); ++i) {
        const auto& event = events[i];
        if (event.Time > to)
            break;
        if (event.Time <= from)
            continue;
        auto target = ResolveTarget(root, event.Target);
        if (!target) {
            log::Warn("Missing animation event target '{}'", event.Target);
            continue;
        }
        const auto& binding = player.events_[i];
        target.world().event(binding.Type).entity(target).ctx(binding.Payload.get()).emit();
    }
}

flecs::system AnimationSystem::Register(flecs::world& ecs) {
    return ecs.system<AnimationPlayer>().kind<phase::Animation>().run(Update);
}

void AnimationSystem::Bind(flecs::entity root, AnimationPlayer& player) {
    const auto world = root.world();
    player.bound_root_ = 0;
    player.bindings_.clear();
    player.events_.clear();
    player.events_.reserve(player.current_->Events.size());
    const auto* owner = ecs_get_world(world);
    for (const auto& event : player.current_->Events) {
        const auto type = EventType(world, event.Type);
        player.events_.push_back({type, MakePayload(owner, type, event)});
    }
    player.bound_world_ = owner;
    player.bindings_.reserve(player.current_->Tracks.size());

    // Body/Weapon/Transform.Position.x resolves relative to this player.
    const auto bind = [&](const auto& track) {
        const auto& path = track.GetPath();
        const auto slash = path.rfind('/');
        std::size_t start = slash == std::string::npos ? 0 : slash + 1;
        auto target = start ? ResolveTarget(root, std::string_view(path).substr(0, slash)) : root;
        if (!target || path.starts_with('/') || path.contains("//"))
            log::Fatal("Missing child in animation path '{}'", path);

        const auto dot = path.find('.', start);
        const auto name = path.substr(start, dot - start);
        flecs::entity_t component = 0;
        target.each([&](flecs::id id) {
            if (!id.is_entity())
                return;
            const char* type_name = ecs_get_name(world, id);
            if (type_name && name == type_name) {
                if (component)
                    log::Fatal("Ambiguous component in animation path '{}'", path);
                component = id;
            }
        });
        if (!component || dot == std::string::npos) {
            log::Fatal("Missing component or property in animation path '{}'", path);
        }

        auto type = component;
        std::size_t offset = 0;
        start = dot + 1;
        while (true) {
            const auto end = path.find('.', start);
            const auto field = path.substr(start, end - start);
            const auto* member = ecs_struct_get_member(world, type, field.c_str());
            if (!member || member->count > 1) {
                log::Fatal("Invalid reflected property in animation path '{}'", path);
            }
            offset += member->offset;
            type = member->type;
            if (end == std::string::npos)
                break;
            start = end + 1;
        }
        using Value = decltype(track.Sample(0.0));
        if (type != world.id<Value>()) {
            log::Fatal("Track type does not match animation property '{}'", path);
        }
        player.bindings_.push_back({target.id(), component, offset});
    };
    for (const auto& track : player.current_->Tracks) {
        std::visit(bind, track);
    }
    player.bound_root_ = root.id();
}

void AnimationSystem::Apply(flecs::entity root, AnimationPlayer& player) {
    const auto& tracks = player.current_->Tracks;
    if (player.bound_world_ != ecs_get_world(root.world()) || player.bound_root_ != root.id() ||
        player.bindings_.size() != tracks.size()) {
        Bind(root, player);
    }

    const auto world = root.world();
    for (std::size_t i = 0; i < tracks.size(); ++i) {
        const auto& binding = player.bindings_[i];
        // Archetype changes can relocate the component between frames.
        const auto apply = [&](const auto& track) {
            if (!world.is_alive(binding.Target)) {
                log::Fatal("Missing animation target for '{}'", track.GetPath());
            }
            auto* data = ecs_get_mut_id(world, binding.Target, binding.Component);
            if (!data) {
                log::Fatal("Missing animation component for '{}'", track.GetPath());
            }
            using Value = decltype(track.Sample(0.0));
            auto* field = static_cast<std::byte*>(data) + binding.Offset;
            *reinterpret_cast<Value*>(field) = track.Sample(player.time_);
        };
        std::visit(apply, tracks[i]);
        ecs_modified_id(world, binding.Target, binding.Component);
    }
    player.dirty_ = false;
}

void AnimationSystem::Update(flecs::iter& it) {
    detail::InvokeQuery(it, [](flecs::iter& rows) {
        while (rows.next()) {
            auto players = rows.field<AnimationPlayer>(0);
            for (auto row : rows) {
                auto& player = players[row];
                const auto step = player.AdvanceTime(rows.delta_time());
                if (player.current_ && player.dirty_) {
                    const auto root = rows.entity(row);
                    Apply(root, player);
                    const auto& clip = *player.current_;
                    double from = step.From;
                    for (std::size_t loop = 0; loop < step.Loops; ++loop) {
                        Dispatch(root, player, from, clip.Duration);
                        from = -1.0; // Include the next loop's events at time zero.
                    }
                    Dispatch(root, player, from, player.time_);
                }
            }
        }
    });
}

} // namespace slop
