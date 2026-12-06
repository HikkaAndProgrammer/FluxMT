// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <array>
#include <deque>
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
#include <fluxmt/drivers/psql/column_type.hpp>
#include <fluxmt/reflect/members.hpp>

// test
#include "support/test_case.hpp"


namespace psql = flux::impl::psql;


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
        ers::u16 b;
        ers::i32 c;
        ers::u32 d;
        ers::i64 e;
        ers::u64 f;
        bool g;
        std::string h;
        ers::date_t i;
        ers::timestamp_t j;
        ers::uuid k;
        ers::maybe<std::string> l;
        ers::maybe<ers::u32> m;

        [[=flux::Column<"", "VARCHAR(120)">]]
        std::string n;

        [[=flux::Column<"", "NUMERIC(12, 2)">]]
        custom_t o;

        flux::impl::numeric_t p;
        flux::impl::decimal_t<2> q;
        ers::maybe<flux::impl::numeric_t> r;
    };

    constexpr auto list = flux::impl::column_list<sample_t>;
}


// Compile-time checks ---------------------------------------------------------

static_assert(flux::ext::psql_type<ers::i16>::name == "SMALLINT");
static_assert(flux::ext::psql_type<ers::u16>::name == "SMALLINT");
static_assert(flux::ext::psql_type<ers::i32>::name == "INTEGER");
static_assert(flux::ext::psql_type<ers::u32>::name == "INTEGER");
static_assert(flux::ext::psql_type<ers::i64>::name == "BIGINT");
static_assert(flux::ext::psql_type<ers::u64>::name == "BIGINT");
static_assert(flux::ext::psql_type<bool>::name == "BOOLEAN");
static_assert(flux::ext::psql_type<std::string>::name == "TEXT");
static_assert(flux::ext::psql_type<ers::date_t>::name == "DATE");
static_assert(flux::ext::psql_type<ers::timestamp_t>::name == "TIMESTAMPTZ");
static_assert(flux::ext::psql_type<ers::uuid>::name == "UUID");
static_assert(flux::ext::psql_type<flux::tsvector>::name == "TSVECTOR");
static_assert(flux::ext::psql_type<utm_t>::name == "JSONB");
static_assert(!flux::ext::psql_type<utm_t>::nullable);
static_assert(flux::ext::psql_type<ers::maybe<utm_t>>::nullable);
static_assert(flux::ext::psql_type<ers::maybe<utm_t>>::name == "JSONB");

static_assert(flux::ext::psql_type<ers::f32>::name == "REAL");
static_assert(flux::ext::psql_type<ers::f64>::name == "DOUBLE PRECISION");
static_assert(flux::ext::psql_type<flux::value_bytes_t>::name == "BYTEA");
static_assert(flux::ext::psql_type<flux::impl::numeric_t>::name == "NUMERIC");
static_assert(flux::ext::psql_type<flux::impl::decimal_t<2>>::name == "NUMERIC(18, 2)");
static_assert(flux::ext::psql_type<flux::impl::decimal_t<0>>::name == "NUMERIC(18, 0)");
static_assert(flux::ext::psql_type<flux::impl::scaled_t<3>>::name == "BIGINT");
static_assert(flux::ext::psql_type<utl::Json>::name == "JSONB");
static_assert(flux::ext::psql_type<utl::OrderedJson>::name == "JSONB");
static_assert(flux::ext::psql_type<color_t>::name == "INTEGER");
static_assert(flux::ext::psql_type<std::vector<ers::i32>>::name == "INTEGER[]");
static_assert(flux::ext::psql_type<std::vector<std::string>>::name == "TEXT[]");
static_assert(flux::ext::psql_type<std::set<ers::i64>>::name == "BIGINT[]");
static_assert(flux::ext::psql_type<std::deque<std::string>>::name == "TEXT[]");
static_assert(flux::ext::psql_type<std::array<bool, 3>>::name == "BOOLEAN[]");
static_assert(flux::ext::psql_type<std::vector<ers::maybe<ers::i32>>>::name == "INTEGER[]");
static_assert(!flux::ext::psql_type<std::vector<ers::i32>>::nullable);
static_assert(flux::ext::psql_type<ers::maybe<std::vector<ers::i32>>>::nullable);

static_assert(!flux::ext::psql_type<ers::u32>::nullable);
static_assert(flux::ext::psql_type<ers::maybe<ers::u32>>::nullable);
static_assert(flux::ext::psql_type<ers::maybe<ers::u32>>::name == "INTEGER");
static_assert(flux::ext::psql_type<ers::maybe<std::string>>::name == "TEXT");

static_assert(psql::HasPsqlType<ers::i64>);
static_assert(psql::HasPsqlType<ers::maybe<bool>>);
static_assert(!psql::HasPsqlType<custom_t>);
static_assert(!psql::HasPsqlType<ers::maybe<custom_t>>);
static_assert(!psql::HasPsqlType<long double>);
static_assert(!psql::HasPsqlType<std::vector<custom_t>>);
static_assert(!psql::HasPsqlType<std::vector<std::vector<ers::i32>>>);
static_assert(!psql::HasPsqlType<std::set<custom_t>>);
static_assert(psql::HasPsqlType<flux::value_bytes_t>);
static_assert(flux::ext::psql_type<flux::value_bytes_t>::name == "BYTEA");

static_assert(psql::column_sql_type<list[0]> == "SMALLINT");
static_assert(psql::column_sql_type<list[3]> == "INTEGER");
static_assert(psql::column_sql_type<list[5]> == "BIGINT");
static_assert(psql::column_sql_type<list[7]> == "TEXT");
static_assert(psql::column_sql_type<list[9]> == "TIMESTAMPTZ");
static_assert(psql::column_sql_type<list[11]> == "TEXT");
static_assert(psql::column_sql_type<list[12]> == "INTEGER");
static_assert(psql::column_sql_type<list[13]> == "VARCHAR(120)");
static_assert(psql::column_sql_type<list[14]> == "NUMERIC(12, 2)");

static_assert(psql::column_sql_type<list[15]> == "NUMERIC");
static_assert(psql::column_sql_type<list[16]> == "NUMERIC(18, 2)");
static_assert(psql::column_sql_type<list[17]> == "NUMERIC");
static_assert(psql::column_is_nullable<list[17]>);
static_assert(!psql::column_is_nullable<list[15]>);

static_assert(!psql::column_is_nullable<list[0]>);
static_assert(!psql::column_is_nullable<list[7]>);
static_assert(psql::column_is_nullable<list[11]>);
static_assert(psql::column_is_nullable<list[12]>);
static_assert(!psql::column_is_nullable<list[13]>);
static_assert(!psql::column_is_nullable<list[14]>);


// Tests -----------------------------------------------------------------------

FLUXMT_TEST_CASE("psql column types: names and nullability", "[psql]") {
    CHECK(psql::column_sql_type<list[2]> == "INTEGER");
    CHECK(psql::column_sql_type<list[13]> == "VARCHAR(120)");
    CHECK(psql::column_is_nullable<list[11]>);
    CHECK_FALSE(psql::column_is_nullable<list[6]>);
}
