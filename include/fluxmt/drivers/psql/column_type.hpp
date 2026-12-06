#pragma once

// std
#include <charconv>
#include <concepts>
#include <meta>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>

// ers
#include <erslib/contrib/json.hpp>
#include <erslib/core/meta.hpp>
#include <erslib/core/type/fixed_string.hpp>
#include <erslib/core/type/general.hpp>
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/time.hpp>
#include <erslib/core/type/uuid.hpp>

// fluxmt
#include <fluxmt/core/numeric.hpp>
#include <fluxmt/core/scaled.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>
#include <fluxmt/reflect/members.hpp>
#include <fluxmt/traits/jsonb.hpp>
#include <fluxmt/traits/tsvector.hpp>


// Extension points ------------------------------------------------------------

namespace flux::ext {
    template<typename T>
    struct psql_type;
}


// Details ---------------------------------------------------------------------

namespace flux::impl::psql {
    template<typename T>
    concept HasPsqlType = requires {
        { ext::psql_type<T>::name } -> std::convertible_to<std::string_view>;
        { ext::psql_type<T>::nullable } -> std::convertible_to<bool>;
    };


    template<ers::fixed_string Name, bool Nullable = false>
    struct sql_column {
        static constexpr std::string_view name = Name.to_sv();
        static constexpr bool nullable = Nullable;
    };


    template<typename T>
    using array_element_t = std::remove_cvref_t<std::ranges::range_value_t<const T>>;

    template<typename T>
    concept IsSqlArray = std::ranges::input_range<const T>
        && !IsStringLike<T>
        && !IsOptionalLike<T>
        && !std::same_as<array_element_t<T>, T>
        && HasPsqlType<array_element_t<T>>
        && !requires { ext::psql_type<array_element_t<T>>::is_array; };


    consteval std::string_view numeric_name(int scale) {
        char buffer[16] {};
        const auto [ptr, ec] = std::to_chars(buffer, buffer + sizeof(buffer), scale);

        return std::define_static_string("NUMERIC(18, " + std::string(buffer, ptr) + ")");
    }

    consteval std::string_view array_name(std::string_view element) {
        return std::define_static_string(std::string(element) + "[]");
    }
}


// Implementation --------------------------------------------------------------

namespace flux::impl::psql {
    template<std::meta::info M>
    constexpr std::string_view column_sql_type = [] {
        using type = ers::meta::member_type_t<M>;

        if constexpr (!column_type_name<M>.empty()) {
            return column_type_name<M>;
        } else {
            static_assert(HasPsqlType<type>,
                "No PostgreSQL column type for this member: specialize flux::ext::psql_type<T> "
                "or annotate the member with flux::Column<\"\", \"SQL type\">.");

            return ext::psql_type<type>::name;
        }
    }();

    template<std::meta::info M>
    constexpr bool column_is_nullable = [] {
        using type = ers::meta::member_type_t<M>;

        if constexpr (HasPsqlType<type>)
            return static_cast<bool>(ext::psql_type<type>::nullable);
        else
            return false;
    }();
}


// Specializations -------------------------------------------------------------

template<>
struct flux::ext::psql_type<ers::i16> : impl::psql::sql_column<"SMALLINT"> {};

template<>
struct flux::ext::psql_type<ers::u16> : impl::psql::sql_column<"SMALLINT"> {};

template<>
struct flux::ext::psql_type<ers::i32> : impl::psql::sql_column<"INTEGER"> {};

template<>
struct flux::ext::psql_type<ers::u32> : impl::psql::sql_column<"INTEGER"> {};

template<>
struct flux::ext::psql_type<ers::i64> : impl::psql::sql_column<"BIGINT"> {};

template<>
struct flux::ext::psql_type<ers::u64> : impl::psql::sql_column<"BIGINT"> {};

template<>
struct flux::ext::psql_type<bool> : impl::psql::sql_column<"BOOLEAN"> {};

template<>
struct flux::ext::psql_type<std::string> : impl::psql::sql_column<"TEXT"> {};

template<>
struct flux::ext::psql_type<ers::date_t> : impl::psql::sql_column<"DATE"> {};

template<>
struct flux::ext::psql_type<ers::timestamp_t> : impl::psql::sql_column<"TIMESTAMPTZ"> {};

template<>
struct flux::ext::psql_type<ers::uuid> : impl::psql::sql_column<"UUID"> {};

template<>
struct flux::ext::psql_type<ers::f32> : impl::psql::sql_column<"REAL"> {};

template<>
struct flux::ext::psql_type<ers::f64> : impl::psql::sql_column<"DOUBLE PRECISION"> {};

template<>
struct flux::ext::psql_type<flux::value_bytes_t> : impl::psql::sql_column<"BYTEA"> {};

template<>
struct flux::ext::psql_type<flux::impl::numeric_t> : impl::psql::sql_column<"NUMERIC"> {};

template<int Scale>
struct flux::ext::psql_type<flux::impl::decimal_t<Scale>> {
    static constexpr std::string_view name = impl::psql::numeric_name(Scale);
    static constexpr bool nullable = false;
};

template<int Scale>
struct flux::ext::psql_type<flux::impl::scaled_t<Scale>> : impl::psql::sql_column<"BIGINT"> {};

template<utl::JsonTraits Traits>
struct flux::ext::psql_type<utl::TNode<Traits>> : impl::psql::sql_column<"JSONB"> {};

template<typename T>
    requires std::is_enum_v<T> && flux::impl::psql::HasPsqlType<std::underlying_type_t<T>>
struct flux::ext::psql_type<T> : psql_type<std::underlying_type_t<T>> {};

template<>
struct flux::ext::psql_type<flux::impl::tsvector> : impl::psql::sql_column<"TSVECTOR"> {};

template<flux::impl::IsJsonbColumn T>
struct flux::ext::psql_type<T> : impl::psql::sql_column<"JSONB"> {};

template<typename T>
    requires flux::impl::psql::IsSqlArray<T>
struct flux::ext::psql_type<T> {
    static constexpr std::string_view name = impl::psql::array_name(psql_type<impl::psql::array_element_t<T>>::name);
    static constexpr bool nullable = false;
    static constexpr bool is_array = true;
};

template<typename T>
    requires flux::impl::psql::HasPsqlType<T>
struct flux::ext::psql_type<ers::maybe<T>> {
    static constexpr std::string_view name = psql_type<T>::name;
    static constexpr bool nullable = true;
};
