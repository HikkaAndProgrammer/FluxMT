#pragma once

// std
#include <concepts>
#include <cstddef>
#include <ranges>
#include <string_view>
#include <type_traits>
#include <utility>

// ers
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/time.hpp>
#include <erslib/core/type/uuid.hpp>

// fluxmt
#include <fluxmt/core/numeric.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/sql/expr/concepts.hpp>
#include <fluxmt/sql/expr/expr.hpp>
#include <fluxmt/sql/expr/factories.hpp>
#include <fluxmt/sql/expr/needs.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    template<typename T>
    struct array_element {
        using type = std::remove_cvref_t<T>;
    };

    template<typename T>
    struct array_element<ers::maybe<T>> {
        using type = std::remove_cvref_t<T>;
    };


    template<typename T>
    consteval std::string_view array_type_name() {
        using U = typename array_element<T>::type;

        if constexpr (std::is_enum_v<U>) {
            return array_type_name<std::underlying_type_t<U>>();
        } else if constexpr (std::same_as<U, bool>) {
            return "BOOLEAN";
        } else if constexpr (std::signed_integral<U>) {
            if constexpr (sizeof(U) <= 2)
                return "SMALLINT";
            else if constexpr (sizeof(U) == 4)
                return "INTEGER";
            else
                return "BIGINT";
        } else if constexpr (std::unsigned_integral<U>) {
            if constexpr (sizeof(U) == 1)
                return "SMALLINT";
            else if constexpr (sizeof(U) == 2)
                return "INTEGER";
            else if constexpr (sizeof(U) == 4)
                return "BIGINT";
            else
                return "NUMERIC";
        } else if constexpr (std::same_as<U, float>) {
            return "REAL";
        } else if constexpr (std::floating_point<U>) {
            return "DOUBLE PRECISION";
        } else if constexpr (std::convertible_to<U, std::string_view>) {
            return "TEXT";
        } else if constexpr (std::same_as<U, value_bytes_t>) {
            return "BYTEA";
        } else if constexpr (std::same_as<U, ers::date_t>) {
            return "DATE";
        } else if constexpr (std::same_as<U, ers::timestamp_t>) {
            return "TIMESTAMPTZ";
        } else if constexpr (std::same_as<U, ers::uuid>) {
            return "UUID";
        } else if constexpr (std::same_as<U, numeric_t>) {
            return "NUMERIC";
        } else {
            static_assert(sizeof(U) == 0, "no SQL type for this array element, pass the type name as the last argument");
        }
    }
}


// Implementation --------------------------------------------------------------

namespace flux::impl::clauses {
    template<std::ranges::input_range R>
    auto empty_array(R&& values, std::string_view type = array_type_name<std::ranges::range_value_t<R>>()) {
        return retype<need_syntax(ESyntax::EmptyArray)>(
            make_empty_array(param(std::forward<R>(values)), type));
    }

    template<IsExprLike C, std::ranges::input_range R>
    auto any_or_empty(C&& column, R&& values, std::string_view type = array_type_name<std::ranges::range_value_t<R>>()) {
        const Expr array = param(std::forward<R>(values));

        return retype<(needs_of<C>() | need_syntax(ESyntax::Any) | need_syntax(ESyntax::EmptyArray))>(
            make_logical(false,
                make_empty_array(array, type),
                make_any(Expr(std::forward<C>(column)), array)));
    }
}
