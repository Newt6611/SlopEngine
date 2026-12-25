#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>

namespace slop {

class Localization {
public:
    void Load(const std::filesystem::path& path, const std::string& language);
    void SetLanguage(const std::string& language);
    void SetFallback(const std::string& language);

    [[nodiscard]] const std::string& GetLanguage() const { return language_; }
    [[nodiscard]] std::uint64_t GetRevision() const { return revision_; }
    [[nodiscard]] std::string Get(const std::string& key) const;
    [[nodiscard]] std::string Get(const std::string& key, const std::string& language) const;

private:
    using Catalog = std::map<std::string, std::string>;
    std::map<std::string, Catalog> catalogs_;
    std::string language_;
    std::string fallback_;
    std::uint64_t revision_ = 1;
};

} // namespace slop
