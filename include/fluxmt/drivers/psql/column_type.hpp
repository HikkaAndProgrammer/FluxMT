#pragma once

// std
#include <concepts>
#include <meta>
#include <string>
#include <string_view>

// ers
#include <erslib/core/meta.hpp>
#include <erslib/core/type/fixed_string.hpp>
#include <erslib/core/type/general.hpp>
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/time.hpp>
#include <erslib/core/type/uuid.hpp>

// fluxmt
#include <fluxmt/reflect/members.hpp>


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

template<typename T>
    requires flux::impl::psql::HasPsqlType<T>
struct flux::ext::psql_type<ers::maybe<T>> {
    static constexpr std::string_view name = psql_type<T>::name;
    static constexpr bool nullable = true;
};
