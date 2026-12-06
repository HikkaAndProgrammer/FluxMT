// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <chrono>
#include <string>
#include <vector>

// ers
#include <erslib/core/type/maybe.hpp>

// fluxmt
#include <fluxmt/core/scaled.hpp>
#include <fluxmt/drivers/psql.hpp>

// test
#include "support/drivers/psql/live.hpp"
#include "support/drivers/psql/target.hpp"
#include "support/live/read_suite.hpp"
#include "support/test_case.hpp"


using test::live::psql_target;
using test::live::Sandbox;


// Details ---------------------------------------------------------------------

namespace {
    template<typename T>
    T value_of(Sandbox& sb, const std::string& sql, std::vector<flux::Value> params = {}) {
        return flux::with_query(sb.db(), flux::statement_t { .text = sql, .params = std::move(params) }).template one<T>();
    }
}


// Shared body -----------------------------------------------------------------

FLUXMT_TEST_CASE("psql read: every value round trips", "[psql]") {
    test::live::read::check_roundtrip<psql_target>();
}

FLUXMT_TEST_CASE("psql read: unsupported parameters are refused", "[psql]") {
    test::live::read::check_refusals<psql_target>();
}

FLUXMT_TEST_CASE("psql read: shapes", "[psql]") {
    test::live::read::check_shapes<psql_target>();
}

FLUXMT_TEST_CASE("psql read: views", "[psql]") {
    test::live::read::check_views<psql_target>();
}

FLUXMT_TEST_CASE("psql read: errors", "[psql]") {
    test::live::read::check_errors<psql_target>();
}


// Arrays ----------------------------------------------------------------------

FLUXMT_TEST_CASE("psql read: array parameters round trip", "[psql]") {
    Sandbox sb;

    const std::vector<std::string> words { "it's", "a,b", "", "NULL", "back\\slash", "say \"hi\"" };

    const auto texts = value_of<std::vector<std::string>>(sb, "SELECT $1::text[]", { flux::Value(flux::value_array_t(words.begin(), words.end())) });

    CHECK(texts == words);

    const auto numbers = value_of<std::vector<int>>(sb, "SELECT $1::int[]", { flux::Value(flux::value_array_t { 1, 2, 3 }) });

    CHECK(numbers == std::vector<int> { 1, 2, 3 });
}


// Numbers ---------------------------------------------------------------------

FLUXMT_TEST_CASE("psql read: numeric aggregates", "[psql]") {
    Sandbox sb;

    flux::with_query(sb.db(), flux::statement_t { .text = sb.sql("CREATE TABLE @.prices (price numeric(18, 2) NOT NULL)") });
    flux::with_query(sb.db(), flux::statement_t { .text = sb.sql("INSERT INTO @.prices VALUES (1.25), (2.50)") });

    const auto sum = value_of<flux::decimal_t<2>>(sb, sb.sql("SELECT sum(price) FROM @.prices"));
    CHECK(sum.units == 375);

    const auto mean = flux::with_query(sb.db(), flux::statement_t { .text = sb.sql("SELECT avg(price) FROM @.prices") });

    CHECK(mean.one<double>() == 1.875);

    const auto narrow = mean.try_one<flux::decimal_t<2>>();

    REQUIRE_FALSE(narrow);
    CHECK(narrow.error().code() == flux::EReadError::OutOfRange);

    CHECK(value_of<int>(sb, "SELECT sum(x) FROM generate_series(1, 4) AS t(x)") == 10);
}


// Time ------------------------------------------------------------------------

FLUXMT_TEST_CASE("psql read: timestamp without zone is read as UTC", "[psql]") {
    Sandbox sb;

    const auto result = flux::with_tx(sb.db(), [](pqxx::work& tx) {
        tx.exec("SET LOCAL TIME ZONE 'Asia/Tokyo'");

        return flux::with_query(tx, flux::statement_t {
            .text = "SELECT TIMESTAMP '2026-11-24 12:30:00.5' AS plain, TIMESTAMPTZ '2026-11-24 12:30:00.5+00' AS zoned"
        });
    }, "zone");

    namespace chr = std::chrono;

    struct both_t {
        ers::timestamp_t plain;
        ers::timestamp_t zoned;
    };

    const auto got = result.template one<both_t>();
    const ers::timestamp_t expected = ers::date_t(chr::year { 2026 } / 11 / 24) + chr::hours { 12 } + chr::minutes { 30 } + chr::milliseconds { 500 };

    CHECK(got.plain == expected);
    CHECK(got.zoned == got.plain);
}


// Json ------------------------------------------------------------------------

FLUXMT_TEST_CASE("psql read: jsonb goes through a text parameter", "[psql]") {
    Sandbox sb;

    const auto doc = value_of<std::string>(sb, "SELECT $1::text::jsonb", { std::string(R"({"b":2,"a":"x"})") });

    CHECK(doc == R"({"a": "x", "b": 2})");
}
