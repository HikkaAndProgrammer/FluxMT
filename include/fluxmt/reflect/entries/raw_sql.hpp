#pragma once

// std
#include <concepts>
#include <string_view>

// ers
#include <erslib/core/type/fixed_string.hpp>


namespace flux::impl {
    template<ers::fixed_string Sql>
    struct raw_sql_t {
        static constexpr std::string_view sql = Sql.to_sv();
    };

    template<ers::fixed_string Sql>
    inline constexpr raw_sql_t<Sql> raw_sql {};

    template<typename T>
    concept IsRawSql = requires {
        { T::sql } -> std::convertible_to<std::string_view>;
    };
}
