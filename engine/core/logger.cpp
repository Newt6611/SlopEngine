#include "engine/core/logger.h"

#include <spdlog/logger.h>
#include <spdlog/sinks/stdout_color_sinks.h>

#include <cstdio>
#include <memory>
#include <string>
#include <utility>

namespace slop::log::detail {
namespace {

spdlog::logger make_console(spdlog::sink_ptr sink) {
    spdlog::logger console("slop", std::move(sink));
    console.set_pattern("[%^%l%$] %s:%#  %v");
    return console;
}

void emit(Level level, std::source_location location, std::string_view message) noexcept {
    try {
        // Synchronous sinks, independent of spdlog's global registry.
        static auto output = make_console(std::make_shared<spdlog::sinks::stdout_color_sink_mt>());
        static auto diagnostics =
            make_console(std::make_shared<spdlog::sinks::stderr_color_sink_mt>());
        const spdlog::source_loc source{location.file_name(), static_cast<int>(location.line()),
                                        location.function_name()};
        switch (level) {
        case Level::INFO:
            output.log(source, spdlog::level::info, message);
            break;
        case Level::WARN:
            diagnostics.log(source, spdlog::level::warn, message);
            break;
        case Level::ERROR:
            diagnostics.log(source, spdlog::level::err, message);
            break;
        case Level::FATAL:
            diagnostics.log(source, spdlog::level::critical, message);
            break;
        }
    } catch (...) {
        // Logging must remain safe during stack unwinding, even if sink creation fails.
        std::fwrite(message.data(), 1, message.size(), stderr);
        std::fputc('\n', stderr);
    }
}

} // namespace

void write(Level level, std::source_location location, std::string_view pattern,
           std::format_args values) noexcept {
    try {
        emit(level, location, std::vformat(pattern, values));
    } catch (...) {
        emit(level, location, pattern);
    }
}

void fail(std::source_location location, std::string_view pattern, std::format_args values) {
    std::string message;
    try {
        message = std::vformat(pattern, values);
    } catch (const std::format_error&) {
        message = pattern;
    }
    emit(Level::FATAL, location, message);
    throw FatalError(message);
}

} // namespace slop::log::detail
