// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <set>
#include <string>
#include <string_view>
#include <vector>

// ers
#include <erslib/contrib/json.hpp>
#include <erslib/core/type/general.hpp>
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/time.hpp>
#include <erslib/core/type/uuid.hpp>

// fluxmt
#include <fluxmt/core/numeric.hpp>
#include <fluxmt/core/scaled.hpp>
#include <fluxmt/drivers/sqlite/column_type.hpp>
#include <fluxmt/reflect/members.hpp>
#include <fluxmt/traits/jsonb.hpp>
#include <fluxmt/traits/tsvector.hpp>

// test
#include "support/test_case.hpp"


namespace lite = flux::impl::sqlite;


// Details ---------------------------------------------------------------------

namespace {
    struct custom_t {};

    enum class color_t : ers::i32 {
        Red,
    };

    struct [[=utl::json_object, =flux::jsonb]] utm_t {
        std::string source;
        ers::maybe<std::string> campaign;
    };

    struct sample_t {
        ers::i16 a;
        ers::u64 b;
        bool c;
        ers::f64 d;
        std::string e;
        ers::date_t f;
        ers::timestamp_t g;
        ers::uuid h;
        flux::value_bytes_t i;
        flux::impl::numeric_t j;
        flux::impl::decimal_t<2> k;
        ers::maybe<std::string> l;
        utm_t m;

        [[=flux::Column<"", "VARCHAR(120)">]]
        std::string n;

        [[=flux::Column<"", "NUMERIC(12, 2)">]]
        custom_t o;
    };

    constexpr auto list = flux::impl::column_list<sample_t>;
}


// Compile-time checks ---------------------------------------------------------

static_assert(flux::ext::sqlite_type<ers::i16>::name == "INTEGER");
static_assert(flux::ext::sqlite_type<ers::u32>::name == "INTEGER");
static_assert(flux::ext::sqlite_type<ers::i64>::name == "INTEGER");
static_assert(flux::ext::sqlite_type<bool>::name == "INTEGER");
static_assert(flux::ext::sqlite_type<color_t>::name == "INTEGER");
static_assert(flux::ext::sqlite_type<ers::f32>::name == "REAL");
static_assert(flux::ext::sqlite_type<ers::f64>::name == "REAL");
static_assert(flux::ext::sqlite_type<std::string>::name == "TEXT");
static_assert(flux::ext::sqlite_type<ers::date_t>::name == "TEXT");
static_assert(flux::ext::sqlite_type<ers::timestamp_t>::name == "TEXT");
static_assert(flux::ext::sqlite_type<ers::uuid>::name == "TEXT");
static_assert(flux::ext::sqlite_type<flux::value_bytes_t>::name == "BLOB");
static_assert(flux::ext::sqlite_type<flux::impl::numeric_t>::name == "TEXT");
static_assert(flux::ext::sqlite_type<flux::impl::decimal_t<2>>::name == "TEXT");
static_assert(flux::ext::sqlite_type<flux::impl::scaled_t<3>>::name == "INTEGER");
static_assert(flux::ext::sqlite_type<utl::Json>::name == "TEXT");
static_assert(flux::ext::sqlite_type<utm_t>::name == "TEXT");

static_assert(!flux::ext::sqlite_type<ers::u32>::nullable);
static_assert(flux::ext::sqlite_type<ers::maybe<ers::u32>>::nullable);
static_assert(flux::ext::sqlite_type<ers::maybe<ers::u32>>::name == "INTEGER");
static_assert(flux::ext::sqlite_type<ers::maybe<utm_t>>::name == "TEXT");

static_assert(!lite::HasSqliteType<custom_t>);
static_assert(!lite::HasSqliteType<ers::maybe<custom_t>>);
static_assert(!lite::HasSqliteType<long double>);
static_assert(!lite::HasSqliteType<flux::tsvector>);
static_assert(!lite::HasSqliteType<std::vector<ers::i32>>);
static_assert(!lite::HasSqliteType<std::set<std::string>>);

static_assert(lite::column_sql_type<list[0]> == "INTEGER");
static_assert(lite::column_sql_type<list[3]> == "REAL");
static_assert(lite::column_sql_type<list[4]> == "TEXT");
static_assert(lite::column_sql_type<list[8]> == "BLOB");
static_assert(lite::column_sql_type<list[9]> == "TEXT");
static_assert(lite::column_sql_type<list[10]> == "TEXT");
static_assert(lite::column_sql_type<list[11]> == "TEXT");
static_assert(lite::column_sql_type<list[12]> == "TEXT");
static_assert(lite::column_sql_type<list[13]> == "VARCHAR(120)");
static_assert(lite::column_sql_type<list[14]> == "NUMERIC(12, 2)");

static_assert(!lite::column_is_nullable<list[0]>);
static_assert(lite::column_is_nullable<list[11]>);
static_assert(!lite::column_is_nullable<list[12]>);
static_assert(!lite::column_is_nullable<list[14]>);


// Tests -----------------------------------------------------------------------

FLUXMT_TEST_CASE("sqlite column types: names and nullability", "[sqlite]") {
    CHECK(lite::column_sql_type<list[0]> == "INTEGER");
    CHECK(lite::column_sql_type<list[8]> == "BLOB");
    CHECK(lite::column_is_nullable<list[11]>);
    CHECK_FALSE(lite::column_is_nullable<list[2]>);
}
