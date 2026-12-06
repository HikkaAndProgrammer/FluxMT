#pragma once

// std
#include <chrono>
#include <cstddef>
#include <functional>
#include <memory>
#include <string_view>

// quill
#include <quill/Logger.h>

// ers
#include <erslib/core/filesystem.hpp>
#include <erslib/core/type/time.hpp>

// export
#include <fluxmt/export.hpp>


namespace flux::impl {
    struct log_t {
        std::string_view backend;
        std::string_view label;
        std::string_view text;
        size_t params = 0;
        ers::duration_t duration;
        std::string_view error;
    };

    using log_fn = std::function<void(const log_t&)>;


    FLUXMT_EXPORT void set_log_hook(log_fn fn);

    FLUXMT_EXPORT std::shared_ptr<const log_fn> log_hook() noexcept;

    FLUXMT_EXPORT void emit_log(const log_fn& fn, const log_t& entry) noexcept;

    FLUXMT_EXPORT log_fn log_to(quill::Logger* logger);
    FLUXMT_EXPORT log_fn log_to_file(const ers::fs::path& path);
}


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::set_log_hook;

    using impl::log_fn;
    using impl::log_t;

    using impl::log_to;
    using impl::log_to_file;
}
