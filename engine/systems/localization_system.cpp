#include "engine/systems/localization_system.h"

#include "engine/components/label.h"
#include "engine/components/localized_text.h"
#include "engine/core/logger.h"
#include "engine/ecs/world.h"
#include "engine/localization/localization.h"

namespace slop {

void LocalizationSystem::OnUpdate(float) {
    const auto revision = localization_.GetRevision();
    GetWorld().Each<LocalizedText, Label>([&](LocalizedText& text, Label& label) {
        if (text.revision_ != revision) {
            text.resolved_ = localization_.Get(text.key_);
            if (text.format_) {
                try {
                    text.resolved_ = text.format_(text.resolved_);
                } catch (const std::format_error& error) {
                    log::Warn("Invalid translation format for {}: {}", text.key_, error.what());
                    text.resolved_ = text.key_;
                }
            }
            text.revision_ = revision;
        }
        if (label.Text != text.resolved_) {
            label.Text = text.resolved_;
        }
    });
}

} // namespace slop
