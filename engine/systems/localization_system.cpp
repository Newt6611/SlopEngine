#include "engine/systems/localization_system.h"

#include "engine/components/label.h"
#include "engine/components/localized_text.h"
#include "engine/core/logger.h"
#include "engine/ecs/pipeline.h"
#include "engine/localization/localization.h"

namespace slop {

flecs::system LocalizationSystem::Register(flecs::world& ecs) {
    return ecs.system<LocalizedText, Label>().kind<phase::Localization>().immediate().each(
        [&catalog = localization_](flecs::iter& it, std::size_t, LocalizedText& text,
                                   Label& label) {
            GuardCallback(it, [&] {
                const auto revision = catalog.GetRevision();
                if (text.revision_ != revision) {
                    text.resolved_ = catalog.Get(text.key_);
                    if (text.format_) {
                        try {
                            text.resolved_ = text.format_(text.resolved_);
                        } catch (const std::format_error& error) {
                            log::Warn("Invalid translation format for {}: {}", text.key_,
                                      error.what());
                            text.resolved_ = text.key_;
                        }
                    }
                    text.revision_ = revision;
                }
                if (label.Text != text.resolved_) {
                    label.Text = text.resolved_;
                }
            });
        });
}

} // namespace slop
