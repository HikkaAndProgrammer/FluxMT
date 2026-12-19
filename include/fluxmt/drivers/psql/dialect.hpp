#pragma once

// std
#include <cstddef>
#include <span>
#include <string>
#include <string_view>

// fluxmt
#include <fluxmt/sql/dialect.hpp>
#include <fluxmt/sql/syntax.hpp>

// export
#include <fluxmt/export.hpp>


namespace flux::impl::psql {
    inline constexpr function_rule_t json_object_as_build {
        .name     = "json_object",
        .spelling = { .text = "jsonb_build_object" },
    };

    inline constexpr function_rule_t json_array_as_build {
        .name     = "json_array",
        .spelling = { .text = "jsonb_build_array" },
    };

    inline constexpr function_rule_t stable_hash_as_md5 {
        .name      = "stable_hash",
        .min_arity = 1,
        .max_arity = 1,
        .spelling  = { .text = "md5" },
    };

    inline constexpr function_rules_t postgres_functions {
        json_object_as_build,
        json_array_as_build,
        stable_hash_as_md5,
    };
}


namespace flux::impl::psql {
    inline constexpr syntax_t postgres_syntax {
        .cast        = &syntax::cast_postfix,
        .ilike       = &syntax::ilike_operator,
        .any         = &syntax::any_native,
        .excluded    = &syntax::excluded_table,
        .empty_array = &syntax::empty_array_cardinality,
        .functions   = postgres_functions,
    };


    class FLUXMT_EXPORT postgres_dialect final : public SqlDialect {
    public:
        postgres_dialect() noexcept;

        std::string_view name() const noexcept override;
        std::string placeholder(size_t index) const override;
        bool is_reserved(std::string_view word) const noexcept override;
    };


    FLUXMT_EXPORT const postgres_dialect& dialect() noexcept;

    FLUXMT_EXPORT std::span<const std::string_view> reserved_words() noexcept;
}
