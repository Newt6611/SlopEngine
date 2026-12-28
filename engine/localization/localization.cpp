#include "engine/localization/localization.h"

#include "engine/core/logger.h"

#include <simdjson.h>

#include <utility>

namespace slop {

void Localization::Load(const std::filesystem::path& path, const std::string& language) {
    auto input = simdjson::padded_string::load(path.native());
    if (input.error()) {
        log::Fatal("Cannot open translation file {}: {}", path.string(),
                   simdjson::error_message(input.error()));
    }
    Catalog catalog;
    try {
        simdjson::ondemand::parser parser;
        auto document = parser.iterate(input.value()).value();
        for (auto field : document.get_object()) {
            const auto key = field.unescaped_key().value();
            const auto text = field.value().get_string().value();
            catalog.insert_or_assign(std::string(key), std::string(text));
        }
        if (!document.at_end())
            log::Fatal("Invalid translation file {}: trailing content", path.string());
    } catch (const simdjson::simdjson_error& error) {
        log::Fatal("Invalid translation file {}: {}", path.string(), error.what());
    }
    catalogs_.insert_or_assign(language, std::move(catalog));
    ++revision_;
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
