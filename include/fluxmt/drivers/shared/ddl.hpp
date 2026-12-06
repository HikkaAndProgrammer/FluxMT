#pragma once

// std
#include <charconv>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>

// ers
#include <erslib/core/type/fixed_string.hpp>

// fluxmt
#include <fluxmt/reflect/entries.hpp>


namespace flux::impl::shared {
    struct constraint_context {
        std::string_view name;
        std::string_view schema;
    };

    struct index_context {
        std::string_view name;
        std::string_view table;
    };


    template<ers::fixed_string Name, bool Nullable = false>
    struct sql_column {
        static constexpr std::string_view name = Name.to_sv();
        static constexpr bool nullable = Nullable;
    };


    template<std::ranges::input_range R>
    consteval std::string join(const R& what, std::string_view separator) {
        std::string out;
        bool first = true;

        for (const auto& it : what) {
            if (!first)
                out += separator;

            out += it;
            first = false;
        }

        return out;
    }

    consteval std::string field_list(std::span<const std::string_view> what) {
        return '(' + join(what, ", ") + ')';
    }

    consteval std::string_view on_delete_text(EActionOnDelete what) {
        switch (what) {
            case EActionOnDelete::Cascade:
                return " ON DELETE CASCADE";

            case EActionOnDelete::SetNull:
                return " ON DELETE SET NULL";

            case EActionOnDelete::SetDefault:
                return " ON DELETE SET DEFAULT";

            case EActionOnDelete::Restrict:
                return " ON DELETE RESTRICT";

            default:
                return "";
        }
    }

    template<typename T>
    consteval std::string sql_literal(const T& value) {
        if constexpr (IsRawSql<T>) {
            return std::string(T::sql);
        } else if constexpr (std::is_same_v<T, bool>) {
            return value ? "TRUE" : "FALSE";
        } else if constexpr (std::is_integral_v<T>) {
            char buffer[32] {};
            const auto [ptr, ec] = std::to_chars(buffer, buffer + sizeof(buffer), value);

            return std::string(buffer, ptr);
        } else {
            static_assert(
                requires { value.to_sv(); },
                "Default<> supports bool, integral, fixed_string and raw_sql values only."
            );

            std::string out = "'";

            for (const char it : value.to_sv()) {
                if (it == '\'')
                    out += '\'';

                out += it;
            }

            out += '\'';
            return out;
        }
    }
}
