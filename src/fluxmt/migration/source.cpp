#include "fluxmt/migration/source.hpp"

// std
#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// ers
#include <erslib/core/algorithm/split.hpp>
#include <erslib/core/convert/number.hpp>
#include <erslib/core/hashing/fnv.hpp>
#include <erslib/core/stdlib/ctype.hpp>
#include <erslib/core/util/string.hpp>

// fluxmt
#include <fluxmt/migration/canonical.hpp>
#include <fluxmt/migration/error_code.hpp>


// Details ---------------------------------------------------------------------

namespace {
    constexpr std::string_view sql_extension = ".sql";
    constexpr std::string_view directive_marker = "flux:";


    bool is_name_char(char c) noexcept {
        return ers::is_lower(c) || ers::is_digit(c) || c == '_';
    }

    bool is_name(std::string_view text, bool allow_dots) noexcept {
        return !text.empty() && std::ranges::all_of(text, [allow_dots](char c) {
            return is_name_char(c) || (allow_dots && c == '.');
        });
    }

    bool is_hash(std::string_view text) noexcept {
        return text.size() == 16 && std::ranges::all_of(text, [](char c) {
            return ers::is_digit(c) || (c >= 'a' && c <= 'f');
        });
    }
}


// File names

namespace {
    struct parsed_name_t {
        std::string id;
        ers::maybe<ers::u32> version;
        flux::impl::EApplyOn on = flux::impl::EApplyOn::Existing;
    };


    ers::maybe<flux::impl::EApplyOn> versioned_mode(std::string_view mode) noexcept {
        using enum flux::impl::EApplyOn;

        if (mode == "existing")
            return Existing;

        if (mode == "fresh")
            return Fresh;

        if (mode == "always")
            return Always;

        return ers::none;
    }

    ers::maybe<parsed_name_t> parse_name(std::string_view filename) {
        if (!filename.ends_with(sql_extension))
            return ers::none;


        auto stem = filename.substr(0, filename.size() - sql_extension.size());
        auto dot = stem.rfind('.');

        if (dot == std::string_view::npos)
            return ers::none;


        auto name = stem.substr(0, dot);
        auto mode = stem.substr(dot + 1);


        if (mode == "repeatable") {
            if (!is_name(name, false))
                return ers::none;

            return parsed_name_t {
                .id      = std::string(name),
                .version = ers::none,
                .on      = flux::impl::EApplyOn::Repeatable,
            };
        }


        auto on = versioned_mode(mode);

        if (!on || name.size() < 6 || name[4] != '_')
            return ers::none;


        auto digits = name.substr(0, 4);

        if (!std::ranges::all_of(digits, [](char c) { return ers::is_digit(c); }) || !is_name(name.substr(5), false))
            return ers::none;

        return parsed_name_t {
            .id      = std::string(name),
            .version = ers::maybe_number<ers::u32>(digits),
            .on      = *on,
        };
    }
}


// Transaction control

namespace {
    std::string_view skip_space(std::string_view text) noexcept {
        size_t i = 0;

        while (i < text.size() && ers::is_space(text[i]))
            ++i;

        return text.substr(i);
    }

    bool consume(std::string_view& text, std::string_view word) {
        if (text.size() < word.size() || ers::to_lower(text.substr(0, word.size())) != word)
            return false;

        text.remove_prefix(word.size());
        return true;
    }

    bool is_control_line(std::string_view text) {
        text = skip_space(text);

        for (std::string_view word : { "begin", "commit", "rollback" }) {
            auto rest = text;

            if (consume(rest, word) && skip_space(rest).starts_with(';'))
                return true;
        }


        auto rest = text;

        if (!consume(rest, "start"))
            return false;


        auto after = skip_space(rest);

        if (after.size() == rest.size())
            return false;


        auto tail = after;
        return consume(tail, "transaction") && skip_space(tail).starts_with(';');
    }

    bool has_transaction_control(std::string_view sql) {
        for (auto line : ers::RegularSplitter(sql, "\n")) {
            if (is_control_line(sql.substr(static_cast<size_t>(line.data() - sql.data()))))
                return true;
        }

        return false;
    }
}


// Directives

namespace {
    ers::Status read_directive(flux::impl::migration_t& out, std::string_view body) {
        auto words = ers::SmartSplitter(body, " \t\v\f")
            | std::ranges::to<std::vector<std::string_view>>();

        if (words.size() == 3 && words[0] == "table" && is_name(words[1], true) && is_hash(words[2])) {
            auto hash = ERS_TRY(ers::try_number<ers::u64>(words[2], 16)
                .context("'{}'", out.id));

            out.claims.push_back({
                .table = std::string(words[1]),
                .hash  = hash,
            });

            return ers::ok;
        }

        if (words.size() == 2 && words[0] == "drop" && is_name(words[1], true)) {
            out.drops.emplace_back(words[1]);
            return ers::ok;
        }

        return ers::make_error(flux::EMigrationError::UnknownDirective, "'{}': unknown directive '{}'.",
            out.id, ers::util::trim(body));
    }

    ers::Status read_directives(flux::impl::migration_t& out) {
        for (auto line : ers::RegularSplitter(out.sql, "\n")) {
            if (!line.starts_with("--"))
                continue;


            auto rest = line.substr(2);

            while (!rest.empty() && (rest.front() == ' ' || rest.front() == '\t'))
                rest.remove_prefix(1);

            if (!rest.starts_with(directive_marker))
                continue;

            ERS_TRY(read_directive(out, rest.substr(directive_marker.size())));
        }


        if ((!out.claims.empty() || !out.drops.empty()) && out.on != flux::impl::EApplyOn::Existing) {
            return ers::make_error(flux::EMigrationError::MisplacedDirective, "'{}': table directives belong to .existing.sql migrations only.",
                out.id);
        }

        return ers::ok;
    }
}


// Implementation --------------------------------------------------------------

ers::Result<flux::impl::migration_t> flux::impl::parse_migration(std::string_view filename, std::string sql) {
    auto name = parse_name(filename);

    if (!name) {
        return ers::make_error(EMigrationError::BadName, "'{}' is not a migration name, "
            "expected 'NNNN_name.{{existing|fresh|always}}.sql' or 'name.repeatable.sql'.",
            filename);
    }


    migration_t out {
        .id      = name->id,
        .version = name->version,
        .on      = name->on,
    };


    std::erase(sql, '\r');


    if (has_transaction_control(sql)) {
        return ers::make_error(EMigrationError::ForbiddenStatement, "'{}: {{BEGIN|COMMIT|ROLLBACK}}' are not allowed, "
            "the whole run is one transaction.",
            out.id);
    }


    out.checksum = ers::Fnv1AHash<std::string_view> {}(canonical_sql(sql));
    out.sql = std::move(sql);

    ERS_TRY(read_directives(out));
    return out;
}

ers::Result<flux::impl::migration_set_t> flux::impl::load_migrations(const ers::fs::path& dir) {
    migration_set_t out;

    if (!ers::fs::is_directory(dir))
        return out;


    for (const auto& entry : ers::fs::directory_iterator(dir)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".sql")
            continue;


        auto text = ERS_TRY(ers::util::try_read_file(entry.path())
            .context("'{}'", entry.path().string()));

        auto migration = ERS_TRY(parse_migration(entry.path().filename().string(), std::move(text))
            .context("'{}'", entry.path().string()));


        auto& bucket = migration.version ? out.versioned : out.repeatable;
        bucket.push_back(std::move(migration));
    }


    std::ranges::sort(out.versioned, {}, &migration_t::version);
    std::ranges::sort(out.repeatable, {}, &migration_t::id);


    if (auto duplicate = std::ranges::adjacent_find(out.versioned, {}, &migration_t::version);
        duplicate != out.versioned.end()) {
        return ers::make_error(EMigrationError::DuplicateVersion, "'{}': version {} is used by more than one migration",
            dir.string(), *duplicate->version);
    }


    return out;
}
