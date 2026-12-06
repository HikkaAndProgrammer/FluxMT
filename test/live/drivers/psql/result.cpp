// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// ers
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/uuid.hpp>

// fluxmt
#include <fluxmt/core/scaled.hpp>
#include <fluxmt/drivers/psql.hpp>

// test
#include "support/drivers/psql/live.hpp"
#include "support/test_case.hpp"


using std::string_literals::operator ""s;


// Details ---------------------------------------------------------------------

namespace {
    namespace chr = std::chrono;

    using test::live::Sandbox;

    pqxx::result query(Sandbox& sb, std::string sql) {
        return flux::with_query(sb.db(), flux::statement_t { .text = std::move(sql) }).native();
    }

    size_t column_of(const pqxx::result& result, const std::string& name) {
        return static_cast<size_t>(result.column_number(name.c_str()));
    }

    template<typename T>
    T first(const pqxx::result& result, const std::string& column) {
        return flux::read_cell<T>(result, 0, column_of(result, column));
    }

    pqxx::result kinds(Sandbox& sb) {
        return query(sb, R"(
            SELECT
                7::int2 AS small,
                70000::int4 AS medium,
                5000000000::int8 AS big,
                1.5::float4 AS single,
                2.25::float8 AS double_,
                true AS flag,
                'hello'::text AS label,
                '\x0aff'::bytea AS blob,
                DATE '2020-02-03' AS day,
                TIMESTAMP '2020-02-03 04:05:06' AS stamp,
                TIMESTAMPTZ '2020-02-03 07:00:00+03' AS zoned,
                '123e4567-e89b-12d3-a456-426614174000'::uuid AS id,
                12.50::numeric(10, 2) AS price,
                '{"a": 1}'::jsonb AS doc,
                NULL::int4 AS nothing
        )");
    }
}


// Shape -----------------------------------------------------------------------

FLUXMT_TEST_CASE("psql result traits describe the result", "[psql]") {
    Sandbox sb;

    STATIC_REQUIRE(flux::impl::HasResultTraits<pqxx::result>);

    const auto result = query(sb, "SELECT 1 AS a, 'x' AS b UNION ALL SELECT 2, 'y'");
    using traits = flux::ext::result_traits<pqxx::result>;

    CHECK(traits::row_count(result) == 2);
    CHECK(traits::column_count(result) == 2);
    CHECK(traits::column_name(result, 0) == "a");
    CHECK(traits::column_name(result, 1) == "b");
}

FLUXMT_TEST_CASE("psql result with no rows still has its columns", "[psql]") {
    Sandbox sb;

    const auto result = query(sb, "SELECT 1 AS a WHERE false");
    using traits = flux::ext::result_traits<pqxx::result>;

    CHECK(traits::row_count(result) == 0);
    CHECK(traits::column_count(result) == 1);
    CHECK(flux::try_cell(result, 0, 0).error().code() == flux::EReadError::NoRows);
}


// Native types ----------------------------------------------------------------

FLUXMT_TEST_CASE("psql cells decode into native numbers, text and bytes", "[psql]") {
    Sandbox sb;
    const auto result = kinds(sb);

    CHECK(first<int>(result, "small") == 7);
    CHECK(first<int>(result, "medium") == 70000);
    CHECK(first<ers::i64>(result, "big") == 5000000000);
    CHECK(first<float>(result, "single") == 1.5f);
    CHECK(first<double>(result, "double_") == 2.25);
    CHECK(first<bool>(result, "flag"));
    CHECK(first<std::string>(result, "label") == "hello");
    CHECK(first<flux::value_bytes_t>(result, "blob") == flux::value_bytes_t{ std::byte{ 0x0a }, std::byte{ 0xff } });
}

FLUXMT_TEST_CASE("psql cells decode into dates, timestamps and uuids", "[psql]") {
    Sandbox sb;
    const auto result = kinds(sb);

    const auto day = ers::date_t(chr::year{ 2020 } / 2 / 3);
    const auto stamp = ers::timestamp_t(day + chr::hours{ 4 } + chr::minutes{ 5 } + chr::seconds{ 6 });

    CHECK(first<ers::date_t>(result, "day") == day);
    CHECK(first<ers::timestamp_t>(result, "stamp") == stamp);
    CHECK(first<ers::timestamp_t>(result, "zoned") == ers::timestamp_t(day + chr::hours{ 4 }));
    CHECK(first<ers::uuid>(result, "id") == ers::to_uuid("123e4567-e89b-12d3-a456-426614174000"));
}

FLUXMT_TEST_CASE("psql numeric and json cells keep their text", "[psql]") {
    Sandbox sb;
    const auto result = kinds(sb);

    CHECK(first<std::string>(result, "price") == "12.50");
    CHECK(first<flux::decimal_t<2>>(result, "price").units == 1250);
    CHECK(first<double>(result, "price") == 12.5);
    CHECK(first<std::string>(result, "doc") == R"({"a": 1})");
}

FLUXMT_TEST_CASE("psql NULL reads as an empty maybe and nothing else", "[psql]") {
    Sandbox sb;
    const auto result = kinds(sb);

    CHECK_FALSE(first<ers::maybe<int>>(result, "nothing"));
    CHECK(first<ers::maybe<int>>(result, "small") == ers::maybe<int>(7));

    const auto plain = flux::try_read_cell<int>(result, 0, column_of(result, "nothing"));

    REQUIRE_FALSE(plain);
    CHECK(plain.error().code() == flux::EReadError::NullValue);
    CHECK(plain.error().to_string().contains("nothing"));
}


// Aggregates ------------------------------------------------------------------

FLUXMT_TEST_CASE("psql sum and avg of integers read into numbers", "[psql]") {
    Sandbox sb;
    const auto result = query(sb, "SELECT sum(x) AS total, avg(x) AS mean FROM generate_series(1, 4) AS t(x)");

    CHECK(first<int>(result, "total") == 10);
    CHECK(first<double>(result, "mean") == 2.5);
    CHECK(first<flux::decimal_t<1>>(result, "mean").units == 25);
}

FLUXMT_TEST_CASE("psql numeric of a fraction does not fit an integer", "[psql]") {
    Sandbox sb;
    const auto result = query(sb, "SELECT 2.5::numeric AS half");

    CHECK(flux::try_read_cell<int>(result, 0, 0).error().code() == flux::EReadError::OutOfRange);
}


// Arrays ----------------------------------------------------------------------

FLUXMT_TEST_CASE("psql arrays read into vectors", "[psql]") {
    Sandbox sb;
    const auto result = query(sb, R"(
        SELECT
            ARRAY[1, 2, 3]::int4[] AS numbers,
            ARRAY['a b', NULL, 'c"d']::text[] AS names,
            '{}'::int4[] AS empty,
            ARRAY[1.5, 2.5]::float8[] AS floats
    )");

    CHECK(first<std::vector<int>>(result, "numbers") == std::vector<int>{ 1, 2, 3 });
    CHECK(first<std::vector<ers::maybe<std::string>>>(result, "names")
        == std::vector<ers::maybe<std::string>>{ "a b"s, ers::none, "c\"d"s });
    CHECK(first<std::vector<int>>(result, "empty").empty());
    CHECK(first<std::vector<double>>(result, "floats") == std::vector<double>{ 1.5, 2.5 });
}

FLUXMT_TEST_CASE("psql array of arrays is refused as a vector", "[psql]") {
    Sandbox sb;
    const auto result = query(sb, "SELECT ARRAY[[1, 2], [3, 4]]::int4[] AS grid");

    CHECK(flux::try_read_cell<std::vector<int>>(result, 0, 0).error().code() == flux::EReadError::TypeMismatch);
    CHECK(first<std::string>(result, "grid") == "{{1,2},{3,4}}");
}


// Errors ----------------------------------------------------------------------

FLUXMT_TEST_CASE("psql cell of another type is a mismatch", "[psql]") {
    Sandbox sb;
    const auto result = kinds(sb);

    CHECK(flux::try_read_cell<int>(result, 0, column_of(result, "label")).error().code() == flux::EReadError::TypeMismatch);
    CHECK(flux::try_read_cell<ers::date_t>(result, 0, column_of(result, "flag")).error().code() == flux::EReadError::TypeMismatch);
}

FLUXMT_TEST_CASE("psql value out of range is reported", "[psql]") {
    Sandbox sb;
    const auto result = kinds(sb);

    CHECK(flux::try_read_cell<std::int16_t>(result, 0, column_of(result, "medium")).error().code() == flux::EReadError::OutOfRange);
}
