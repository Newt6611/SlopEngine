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

void SpriteAnimationSystem::OnUpdate(float delta_time) {
    if (!std::isfinite(delta_time) || delta_time < 0.0f) {
        log::Fatal("Animation delta time must be finite and non-negative");
    }

    std::vector<std::shared_ptr<SpriteAnimator::Callback>> pending;
    GetWorld().Each<SpriteAnimator, SpriteRenderer>([&](SpriteAnimator& animator,
                                                        SpriteRenderer& renderer) {
        const auto& clip = *animator.clip_;
        const auto queue_frame = [&] {
            const auto& callbacks = animator.frame_callbacks_;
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
                    if (animator.on_complete_) {
                        pending.push_back(animator.on_complete_);
                    }
                    break;
                }
                queue_frame();
            }
        }
        renderer.Sprite = &clip.Frames[animator.frame_].Sprite;
    });

    // User code may add or remove entities. Finish the ECS iteration first.
    for (const auto& callback : pending) {
        (*callback)();
    }
}

} // namespace slop
