#pragma once

// std
#include <concepts>
#include <meta>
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
#include <fluxmt/drivers/shared/ddl.hpp>
#include <fluxmt/reflect/members.hpp>
#include <fluxmt/traits/jsonb.hpp>


// Extension points ------------------------------------------------------------

namespace flux::ext {
    template<typename T>
    struct sqlite_type;
}


// Details ---------------------------------------------------------------------

namespace flux::impl::sqlite {
    template<typename T>
    concept HasSqliteType = requires {
        { ext::sqlite_type<T>::name } -> std::convertible_to<std::string_view>;
        { ext::sqlite_type<T>::nullable } -> std::convertible_to<bool>;
    };


    using shared::sql_column;
}


// Implementation --------------------------------------------------------------

namespace flux::impl::sqlite {
    template<std::meta::info M>
    constexpr std::string_view column_sql_type = [] {
        using type = ers::meta::member_type_t<M>;

        if constexpr (!column_type_name<M>.empty()) {
            return column_type_name<M>;
        } else {
            static_assert(HasSqliteType<type>,
                "No SQLite column type for this member: specialize flux::ext::sqlite_type<T> "
                "or annotate the member with flux::Column<\"\", \"SQL type\">.");

            return ext::sqlite_type<type>::name;
        }
    }();

    template<std::meta::info M>
    constexpr bool column_is_nullable = [] {
        using type = ers::meta::member_type_t<M>;

        if constexpr (HasSqliteType<type>)
            return static_cast<bool>(ext::sqlite_type<type>::nullable);
        else
            return false;
    }();
}


// Specializations -------------------------------------------------------------

template<>
struct flux::ext::sqlite_type<ers::i16> : impl::sqlite::sql_column<"INTEGER"> {};

template<>
struct flux::ext::sqlite_type<ers::u16> : impl::sqlite::sql_column<"INTEGER"> {};

template<>
struct flux::ext::sqlite_type<ers::i32> : impl::sqlite::sql_column<"INTEGER"> {};

template<>
struct flux::ext::sqlite_type<ers::u32> : impl::sqlite::sql_column<"INTEGER"> {};

template<>
struct flux::ext::sqlite_type<ers::i64> : impl::sqlite::sql_column<"INTEGER"> {};

template<>
struct flux::ext::sqlite_type<ers::u64> : impl::sqlite::sql_column<"INTEGER"> {};

template<>
struct flux::ext::sqlite_type<bool> : impl::sqlite::sql_column<"INTEGER"> {};

template<>
struct flux::ext::sqlite_type<ers::f32> : impl::sqlite::sql_column<"REAL"> {};

template<>
struct flux::ext::sqlite_type<ers::f64> : impl::sqlite::sql_column<"REAL"> {};

template<>
struct flux::ext::sqlite_type<std::string> : impl::sqlite::sql_column<"TEXT"> {};

template<>
struct flux::ext::sqlite_type<ers::date_t> : impl::sqlite::sql_column<"TEXT"> {};

template<>
struct flux::ext::sqlite_type<ers::timestamp_t> : impl::sqlite::sql_column<"TEXT"> {};

template<>
struct flux::ext::sqlite_type<ers::uuid> : impl::sqlite::sql_column<"TEXT"> {};

template<>
struct flux::ext::sqlite_type<flux::value_bytes_t> : impl::sqlite::sql_column<"BLOB"> {};

template<>
struct flux::ext::sqlite_type<flux::impl::numeric_t> : impl::sqlite::sql_column<"TEXT"> {};

template<int Scale>
struct flux::ext::sqlite_type<flux::impl::decimal_t<Scale>> : impl::sqlite::sql_column<"TEXT"> {};

template<int Scale>
struct flux::ext::sqlite_type<flux::impl::scaled_t<Scale>> : impl::sqlite::sql_column<"INTEGER"> {};

template<utl::JsonTraits Traits>
struct flux::ext::sqlite_type<utl::TNode<Traits>> : impl::sqlite::sql_column<"TEXT"> {};

template<flux::impl::IsJsonbColumn T>
struct flux::ext::sqlite_type<T> : impl::sqlite::sql_column<"TEXT"> {};

template<typename T>
    requires std::is_enum_v<T> && flux::impl::sqlite::HasSqliteType<std::underlying_type_t<T>>
struct flux::ext::sqlite_type<T> : sqlite_type<std::underlying_type_t<T>> {};

template<typename T>
    requires flux::impl::sqlite::HasSqliteType<T>
struct flux::ext::sqlite_type<ers::maybe<T>> {
    static constexpr std::string_view name = sqlite_type<T>::name;
    static constexpr bool nullable = true;
};
