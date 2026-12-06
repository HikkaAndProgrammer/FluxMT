// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <string>
#include <string_view>

// ers
#include <erslib/core/type/general.hpp>
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/time.hpp>
#include <erslib/core/type/uuid.hpp>

// fluxmt
#include <fluxmt/drivers/psql/column_type.hpp>
#include <fluxmt/reflect/members.hpp>

// test
#include "support/test_case.hpp"


namespace psql = flux::impl::psql;


// Details ---------------------------------------------------------------------

namespace {
    struct custom_t {};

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

static_assert(!flux::ext::psql_type<ers::u32>::nullable);
static_assert(flux::ext::psql_type<ers::maybe<ers::u32>>::nullable);
static_assert(flux::ext::psql_type<ers::maybe<ers::u32>>::name == "INTEGER");
static_assert(flux::ext::psql_type<ers::maybe<std::string>>::name == "TEXT");

static_assert(psql::HasPsqlType<ers::i64>);
static_assert(psql::HasPsqlType<ers::maybe<bool>>);
static_assert(!psql::HasPsqlType<custom_t>);
static_assert(!psql::HasPsqlType<ers::maybe<custom_t>>);
static_assert(!psql::HasPsqlType<double>);

static_assert(psql::column_sql_type<list[0]> == "SMALLINT");
static_assert(psql::column_sql_type<list[3]> == "INTEGER");
static_assert(psql::column_sql_type<list[5]> == "BIGINT");
static_assert(psql::column_sql_type<list[7]> == "TEXT");
static_assert(psql::column_sql_type<list[9]> == "TIMESTAMPTZ");
static_assert(psql::column_sql_type<list[11]> == "TEXT");
static_assert(psql::column_sql_type<list[12]> == "INTEGER");
static_assert(psql::column_sql_type<list[13]> == "VARCHAR(120)");
static_assert(psql::column_sql_type<list[14]> == "NUMERIC(12, 2)");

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
