#pragma once

#include <format>
#include <source_location>
#include <stdexcept>
#include <string_view>
#include <type_traits>

namespace slop::log {

// Already logged at the failure site. Catch at the application boundary after RAII cleanup.
class FatalError final : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

namespace detail {

// Capture the caller before entering the variadic logging functions.
template <typename... args> struct Format {
    std::format_string<args...> Text;
    std::source_location Location;

    consteval Format(const char* pattern,
                     std::source_location source = std::source_location::current())
        : Text(pattern), Location(source) {}
};

enum class Level { INFO, WARN, ERROR, FATAL };

void Write(Level level, std::source_location location, std::string_view pattern,
           std::format_args values) noexcept;
[[noreturn]] void Fail(std::source_location location, std::string_view pattern,
                       std::format_args values);

} // namespace detail

template <typename... args>
void Info(detail::Format<std::type_identity_t<args>...> format, args&&... values) noexcept {
    detail::Write(detail::Level::INFO, format.Location, format.Text.get(),
                  std::make_format_args(values...));
}

template <typename... args>
void Warn(detail::Format<std::type_identity_t<args>...> format, args&&... values) noexcept {
    detail::Write(detail::Level::WARN, format.Location, format.Text.get(),
                  std::make_format_args(values...));
}

template <typename... args>
void Error(detail::Format<std::type_identity_t<args>...> format, args&&... values) noexcept {
    detail::Write(detail::Level::ERROR, format.Location, format.Text.get(),
                  std::make_format_args(values...));
}

template <typename... args>
[[noreturn]] void Fatal(detail::Format<std::type_identity_t<args>...> format, args&&... values) {
    detail::Fail(format.Location, format.Text.get(), std::make_format_args(values...));
}

} // namespace slop::log
