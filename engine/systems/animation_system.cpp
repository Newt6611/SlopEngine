#include "engine/systems/animation_system.h"

#include "engine/assets/animation_clip.h"
#include "engine/components/animation_player.h"
#include "engine/components/audio_source.h"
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

void Dispatch(flecs::entity root, const AnimationClip& clip, double from, double to) {
    for (const auto& event : clip.Events) {
        if (event.Time > to)
            break;
        if (event.Time <= from)
            continue;
        auto target = ResolveTarget(root, event.Target);
        if (!target) {
            log::Warn("Missing animation event target '{}'", event.Target);
            continue;
        }
        switch (event.Type) {
        case AnimationEventType::PLAY_AUDIO_CUE:
            target.emit<PlayAudioCue>({event.Cue});
            break;
        case AnimationEventType::PLAY_AUDIO:
            target.emit<PlayAudio>();
            break;
        case AnimationEventType::PAUSE_AUDIO:
            target.emit<PauseAudio>();
            break;
        case AnimationEventType::STOP_AUDIO:
            target.emit<StopAudio>();
            break;
        }
    }
}
} // namespace

flecs::system AnimationSystem::Register(flecs::world& ecs) {
    // Register event IDs before Flecs enters the read-only pipeline.
    ecs.id<PlayAudioCue>();
    ecs.id<PlayAudio>();
    ecs.id<PauseAudio>();
    ecs.id<StopAudio>();
    return ecs.system<AnimationPlayer>().kind<phase::Animation>().run(Update);
}

void AnimationSystem::Bind(flecs::entity root, AnimationPlayer& player) {
    const auto world = root.world();
    player.bindings_.clear();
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
    if (player.bound_root_ != root.id() || player.bindings_.size() != tracks.size()) {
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
                        Dispatch(root, clip, from, clip.Duration);
                        from = -1.0; // Include the next loop's events at time zero.
                    }
                    Dispatch(root, clip, from, player.time_);
                }
            }
        }
    });
}

} // namespace slop
