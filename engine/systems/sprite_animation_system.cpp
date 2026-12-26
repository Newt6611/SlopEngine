#include "engine/systems/sprite_animation_system.h"

#include "engine/assets/sprite_animation_clip.h"
#include "engine/components/sprite_animator.h"
#include "engine/components/sprite_renderer.h"
#include "engine/core/logger.h"
#include "engine/ecs/world.h"

#include <cmath>
#include <memory>
#include <vector>

namespace slop {

flecs::system SpriteAnimationSystem::Register(flecs::world& ecs) {
    return ecs.system<SpriteAnimator, SpriteRenderer>().kind<phase::Animation>().immediate().run(
        Update);
}

void SpriteAnimationSystem::Update(flecs::iter& it) {
    const auto delta_time = it.delta_time();
    std::vector<std::shared_ptr<SpriteAnimator::Callback>> pending;
    const auto advance = [&](SpriteAnimator& animator, SpriteRenderer& renderer) {
        if (!animator.current_) {
            return;
        }
        const auto& clip = animator.current_->Clip;
        const auto handlers = animator.handlers_.find(animator.current_);
        const auto queue_frame = [&] {
            if (handlers == animator.handlers_.end()) {
                return;
            }
            const auto& callbacks = handlers->second.Frames;
            if (auto it = callbacks.find(animator.frame_); it != callbacks.end()) {
                pending.push_back(it->second);
            }
        };

        if (animator.IsPlaying()) {
            if (animator.first_frame_pending_) {
                queue_frame();
                animator.first_frame_pending_ = false;
            }

            // Keep the remainder and visit every crossed frame, even after a slow update.
            animator.elapsed_ += static_cast<double>(delta_time) * animator.speed_;
            while (animator.elapsed_ >= clip.Frames[animator.frame_].Duration) {
                const double remaining = animator.elapsed_ - clip.Frames[animator.frame_].Duration;
                if (remaining == animator.elapsed_ && clip.Loop) {
                    log::Fatal("Animation time step is too large for the frame duration");
                }
                animator.elapsed_ = remaining;
                if (animator.frame_ + 1 < clip.Frames.size()) {
                    ++animator.frame_;
                } else if (clip.Loop) {
                    animator.frame_ = 0;
                } else {
                    animator.state_ = SpriteAnimator::State::STOPPED;
                    animator.elapsed_ = 0.0;
                    if (handlers != animator.handlers_.end() && handlers->second.Complete) {
                        pending.push_back(handlers->second.Complete);
                    }
                    break;
                }
                queue_frame();
            }
        }
        renderer.Sprite = &clip.Frames[animator.frame_].Sprite;
    };

    detail::InvokeQuery(it, [&](flecs::iter& rows) {
        if (!std::isfinite(delta_time) || delta_time < 0.0f) {
            log::Fatal("Animation delta time must be finite and non-negative");
        }

        while (rows.next()) {
            auto animators = rows.field<SpriteAnimator>(0);
            auto renderers = rows.field<SpriteRenderer>(1);
            for (auto row : rows) {
                advance(animators[row], renderers[row]);
            }
        }
    });

    // User code may add or remove entities. Finish the ECS iteration first.
    detail::InvokeSystem(it, [&] {
        for (const auto& callback : pending) {
            (*callback)();
        }
    });
}

} // namespace slop
