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
    std::format_string<args...> text;
    std::source_location location;

    consteval Format(const char* pattern,
                     std::source_location source = std::source_location::current())
        : text(pattern), location(source) {}
};

enum class Level { INFO, WARN, ERROR, FATAL };

void write(Level level, std::source_location location, std::string_view pattern,
           std::format_args values) noexcept;
[[noreturn]] void fail(std::source_location location, std::string_view pattern,
                       std::format_args values);

} // namespace detail

template <typename... args>
void info(detail::Format<std::type_identity_t<args>...> format, args&&... values) noexcept {
    detail::write(detail::Level::INFO, format.location, format.text.get(),
                  std::make_format_args(values...));
}

template <typename... args>
void warn(detail::Format<std::type_identity_t<args>...> format, args&&... values) noexcept {
    detail::write(detail::Level::WARN, format.location, format.text.get(),
                  std::make_format_args(values...));
}

template <typename... args>
void error(detail::Format<std::type_identity_t<args>...> format, args&&... values) noexcept {
    detail::write(detail::Level::ERROR, format.location, format.text.get(),
                  std::make_format_args(values...));
}

template <typename... args>
[[noreturn]] void fatal(detail::Format<std::type_identity_t<args>...> format, args&&... values) {
    detail::fail(format.location, format.text.get(), std::make_format_args(values...));
}

} // namespace slop::log
