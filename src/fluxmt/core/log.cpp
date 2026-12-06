#include "fluxmt/core/log.hpp"

// std
#include <chrono>
#include <format>
#include <string>

// quill
#include <quill/LogMacros.h>
#include <quill/Logger.h>

// ers
#include <erslib/core/thread_safe/snapshot.hpp>
#include <erslib/core/util/string.hpp>
#include <erslib/logging/factory.hpp>


// Details ---------------------------------------------------------------------

namespace {
    auto& hook() {
        static ers::thread_safe::Snapshot<flux::impl::log_fn> out;
        return out;
    }

    std::string one_line(std::string_view text) {
        return ers::util::replace(text, "\n", " ");
    }
}


// Implementation --------------------------------------------------------------

void flux::impl::set_log_hook(log_fn fn) {
    hook().replace(std::move(fn));
}

std::shared_ptr<const flux::impl::log_fn> flux::impl::log_hook() noexcept {
    auto current = hook().get();
    return current && *current
        ? current
        : std::shared_ptr<const log_fn>();
}

void flux::impl::emit_log(const log_fn& fn, const log_t& entry) noexcept try {
    fn(entry);
} catch (...) {
}


flux::log_fn flux::impl::log_to(quill::Logger* logger) {
    return [logger](const log_t& entry) {
        std::string backend(entry.backend);
        std::string label(entry.label.empty() ? "-" : entry.label);

        auto text = one_line(entry.text);
        auto ms = std::chrono::duration<double, std::milli>(entry.duration).count();

        if (entry.error.empty()) {
            LOG_INFO(logger, "{} {} {:.3f}ms {}",
                backend, label, ms, text);
        } else {
            LOG_ERROR(logger, "{} {} {:.3f}ms {} -- FAILED: {}",
                backend, label, ms, text, one_line(entry.error));
        }
    };
}

flux::impl::log_fn flux::impl::log_to_file(const ers::fs::path& path) {
    return log_to(ers::logging::make_logger({
        .name              = std::format("fluxmt.sql:{}", path.generic_string()),
        .file              = path,
        .pattern           = "%(time) %(message)",
        .timestamp         = "%Y-%m-%dT%H:%M:%S.%Qms",
        .mirror_to_console = false,
    }));
}
