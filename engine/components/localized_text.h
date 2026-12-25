#pragma once

#include <cstdint>
#include <format>
#include <functional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace slop {

class LocalizedText {
public:
    explicit LocalizedText(std::string key) : key_(std::move(key)) {}

    [[nodiscard]] const std::string& GetKey() const { return key_; }
    void SetKey(std::string key) {
        if (key_ != key) {
            key_ = std::move(key);
            revision_ = 0;
        }
    }

    // Formatting can happen many frames later, including after a language change.
    template <typename... Args> void SetArgs(const Args&... args) {
        if constexpr (sizeof...(Args) == 0) {
            format_ = {};
        } else {
            format_ = [... values = Own(args)](std::string_view pattern) {
                return std::vformat(pattern, std::make_format_args(values...));
            };
        }
        revision_ = 0;
    }

private:
    friend class LocalizationSystem;

    template <typename T> static auto Own(const T& value) {
        if constexpr (std::is_convertible_v<const T&, std::string_view>) {
            return std::string(value);
        } else {
            return value;
        }
    }

    std::string key_;
    std::function<std::string(std::string_view)> format_;
    std::uint64_t revision_ = 0;
    std::string resolved_;
};

} // namespace slop
