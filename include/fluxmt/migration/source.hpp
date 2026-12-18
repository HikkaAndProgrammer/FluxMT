#pragma once

// std
#include <string>
#include <string_view>

// ers
#include <erslib/core/filesystem.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/migration/types.hpp>

// export
#include <fluxmt/export.hpp>


namespace flux::impl {
    FLUXMT_EXPORT ers::Result<migration_t> parse_migration(std::string_view filename, std::string sql);
    FLUXMT_EXPORT ers::Result<migration_set_t> load_migrations(const ers::fs::path& dir);
}
