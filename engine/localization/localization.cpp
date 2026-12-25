#include "engine/localization/localization.h"

#include "engine/core/logger.h"

#include <nlohmann/json.hpp>

#include <fstream>

namespace slop {

void Localization::Load(const std::filesystem::path& path, const std::string& language) {
    std::ifstream file(path);
    if (!file) {
        log::Fatal("Cannot open translation file {}", path.string());
    }
    try {
        auto catalog = nlohmann::json::parse(file).get<Catalog>();
        catalogs_.insert_or_assign(language, std::move(catalog));
        ++revision_;
    } catch (const nlohmann::json::exception& error) {
        log::Fatal("Invalid translation file {}: {}", path.string(), error.what());
    }
}

void Localization::SetLanguage(const std::string& language) {
    if (language_ != language) {
        language_ = language;
        ++revision_;
    }
}

void Localization::SetFallback(const std::string& language) {
    if (fallback_ != language) {
        fallback_ = language;
        ++revision_;
    }
}

std::string Localization::Get(const std::string& key) const { return Get(key, language_); }

std::string Localization::Get(const std::string& key, const std::string& language) const {
    for (const auto* code : {&language, &fallback_}) {
        const auto catalog = catalogs_.find(*code);
        if (catalog != catalogs_.end()) {
            const auto entry = catalog->second.find(key);
            if (entry != catalog->second.end()) {
                return entry->second;
            }
        }
    }
    return key;
}

} // namespace slop
