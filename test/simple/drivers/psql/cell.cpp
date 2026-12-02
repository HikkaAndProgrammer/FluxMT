// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <chrono>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// ers
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/uuid.hpp>

// fluxmt
#include <fluxmt/core/scaled.hpp>
#include <fluxmt/drivers/psql.hpp>
#include <fluxmt/drivers/psql/cell.hpp>

// test
#include "support/test_case.hpp"


using std::string_literals::operator ""s;


// Details ---------------------------------------------------------------------

namespace {
    namespace chr = std::chrono;

    constexpr ers::u32 bool_oid = 16;
    constexpr ers::u32 bytea_oid = 17;
    constexpr ers::u32 int8_oid = 20;
    constexpr ers::u32 int4_oid = 23;
    constexpr ers::u32 text_oid = 25;
    constexpr ers::u32 jsonb_oid = 3802;
    constexpr ers::u32 float8_oid = 701;
    constexpr ers::u32 date_oid = 1082;
    constexpr ers::u32 timestamp_oid = 1114;
    constexpr ers::u32 timestamptz_oid = 1184;
    constexpr ers::u32 numeric_oid = 1700;
    constexpr ers::u32 uuid_oid = 2950;

    constexpr ers::u32 bytea_array_oid = 1001;
    constexpr ers::u32 int4_array_oid = 1007;
    constexpr ers::u32 text_array_oid = 1009;

    flux::Value read(ers::u32 type, std::string_view text) {
        auto cell = flux::impl::psql::decode_cell(type, text);
        REQUIRE(cell);

        return *cell;
    }

    std::error_code failure(ers::u32 type, std::string_view text) {
        auto cell = flux::impl::psql::decode_cell(type, text);
        REQUIRE_FALSE(cell);

        return cell.error().code();
    }

    flux::Value integer(ers::i64 number) {
        return flux::Value(number);
    }
}


// Scalars ---------------------------------------------------------------------

FLUXMT_TEST_CASE("psql cell reads booleans", "[psql]") {
    CHECK(read(bool_oid, "t") == flux::Value(true));
    CHECK(read(bool_oid, "f") == flux::Value(false));
    CHECK(failure(bool_oid, "true") == flux::EReadError::MalformedCell);
}

FLUXMT_TEST_CASE("psql cell reads every integer width as i64", "[psql]") {
    CHECK(read(int4_oid, "-42") == integer(-42));
    CHECK(read(21, "7") == integer(7));
    CHECK(read(26, "4294967295") == integer(4294967295));
    CHECK(read(int8_oid, "9223372036854775807") == integer(9223372036854775807));

    CHECK(failure(int4_oid, "4x") == flux::EReadError::MalformedCell);
    CHECK(failure(int4_oid, "") == flux::EReadError::MalformedCell);
    CHECK(failure(int8_oid, "9223372036854775808") == flux::EReadError::MalformedCell);
}

FLUXMT_TEST_CASE("psql cell reads floats and their special values", "[psql]") {
    CHECK(read(float8_oid, "1.5") == flux::Value(ers::f64{ 1.5 }));
    CHECK(read(700, "-2.5e-05") == flux::Value(ers::f64{ -2.5e-05 }));

    CHECK(std::isnan(*read(float8_oid, "NaN").get_if<ers::f64>()));
    CHECK(*read(float8_oid, "Infinity").get_if<ers::f64>() > 0);
    CHECK(*read(float8_oid, "-Infinity").get_if<ers::f64>() < 0);
    CHECK(failure(float8_oid, "1.5.2") == flux::EReadError::MalformedCell);
}

FLUXMT_TEST_CASE("psql cell reads bytea in hex form", "[psql]") {
    CHECK(read(bytea_oid, "\\x0aFF") == flux::Value(flux::value_bytes_t{ std::byte{ 0x0a }, std::byte{ 0xff } }));
    CHECK(read(bytea_oid, "\\x") == flux::Value(flux::value_bytes_t{}));

    CHECK(failure(bytea_oid, "\\xz1") == flux::EReadError::MalformedCell);
    CHECK(failure(bytea_oid, "\\x123") == flux::EReadError::MalformedCell);
    CHECK(failure(bytea_oid, "abc") == flux::EReadError::MalformedCell);
}

FLUXMT_TEST_CASE("psql cell keeps every other type as text", "[psql]") {
    CHECK(read(text_oid, "hello") == flux::Value("hello"s));
    CHECK(read(1043, "") == flux::Value(""s));
    CHECK(read(1186, "1 day") == flux::Value("1 day"s));
    CHECK(read(99999, "label") == flux::Value("label"s));
}

FLUXMT_TEST_CASE("psql cell keeps json with its kind", "[psql]") {
    CHECK(read(jsonb_oid, R"({"a": 1})") == flux::Value(flux::custom_value_t { "jsonb", R"({"a": 1})" }));
    CHECK(read(114, "[1]") == flux::Value(flux::custom_value_t { "json", "[1]" }));
}


// Time ------------------------------------------------------------------------

FLUXMT_TEST_CASE("psql cell reads dates", "[psql]") {
    CHECK(read(date_oid, "2020-02-03") == flux::Value(ers::date_t(chr::year{ 2020 } / 2 / 3)));
    CHECK(failure(date_oid, "yesterday") == flux::EReadError::MalformedCell);
}

FLUXMT_TEST_CASE("psql timestamp without a zone is UTC", "[psql]") {
    const auto expected = ers::timestamp_t(ers::date_t(chr::year{ 2020 } / 2 / 3) + chr::hours{ 4 } + chr::minutes{ 5 } + chr::seconds{ 6 });

    CHECK(read(timestamp_oid, "2020-02-03 04:05:06") == flux::Value(expected));
    CHECK(read(timestamp_oid, "2020-02-03 04:05:06.5") == flux::Value(expected + chr::milliseconds{ 500 }));
}

FLUXMT_TEST_CASE("psql timestamptz needs its offset", "[psql]") {
    const auto utc = ers::timestamp_t(ers::date_t(chr::year{ 2020 } / 2 / 3) + chr::hours{ 4 });

    CHECK(read(timestamptz_oid, "2020-02-03 04:00:00+00") == flux::Value(utc));
    CHECK(read(timestamptz_oid, "2020-02-03 07:00:00+03") == flux::Value(utc));
    CHECK(failure(timestamptz_oid, "2020-02-03 04:00:00") == flux::EReadError::MalformedCell);
}

FLUXMT_TEST_CASE("psql cell reads uuids", "[psql]") {
    const std::string text = "123e4567-e89b-12d3-a456-426614174000";

    CHECK(read(uuid_oid, text) == flux::Value(ers::to_uuid(text)));
    CHECK(failure(uuid_oid, "not-a-uuid") == flux::EReadError::MalformedCell);
}


// Numeric ---------------------------------------------------------------------

FLUXMT_TEST_CASE("psql numeric keeps every digit and its scale", "[psql]") {
    CHECK(read(numeric_oid, "12.50") == flux::Value(flux::custom_value_t { "numeric", "12.50" }));
    CHECK(read(numeric_oid, "-0.001") == flux::Value(flux::custom_value_t { "numeric", "-0.001" }));
    CHECK(read(numeric_oid, "NaN") == flux::Value(flux::custom_value_t { "numeric", "NaN" }));
    CHECK(failure(numeric_oid, "1e3") == flux::EReadError::MalformedCell);
}

FLUXMT_TEST_CASE("psql numeric cell decodes into numbers and text", "[psql]") {
    CHECK(flux::decode<int>(read(numeric_oid, "12")) == 12);
    CHECK(flux::decode<double>(read(numeric_oid, "12.5")) == 12.5);
    CHECK(flux::decode<std::string>(read(numeric_oid, "12.50")) == "12.50");
    CHECK(flux::decode<flux::decimal_t<2>>(read(numeric_oid, "12.50")).units == 1250);
}


// Arrays ----------------------------------------------------------------------

FLUXMT_TEST_CASE("psql cell reads one-dimensional arrays", "[psql]") {
    CHECK(read(int4_array_oid, "{1,2,3}") == flux::Value(flux::value_array_t{ integer(1), integer(2), integer(3) }));
    CHECK(read(int4_array_oid, "{}") == flux::Value(flux::value_array_t{}));
    CHECK(read(int4_array_oid, "{1,NULL,3}") == flux::Value(flux::value_array_t{ integer(1), flux::Value(), integer(3) }));
}

FLUXMT_TEST_CASE("psql text array unquotes and unescapes its elements", "[psql]") {
    const auto cell = read(text_array_oid, R"({"a b","c\"d","back\\slash","NULL",e,NULL,""})");

    CHECK(cell == flux::Value(flux::value_array_t{
        "a b"s, "c\"d"s, "back\\slash"s, "NULL"s, "e"s, flux::Value(), ""s
    }));
}

FLUXMT_TEST_CASE("psql bytea array keeps its hex elements", "[psql]") {
    CHECK(read(bytea_array_oid, R"({"\\x0aff"})")
        == flux::Value(flux::value_array_t{ flux::value_bytes_t{ std::byte{ 0x0a }, std::byte{ 0xff } } }));
}

FLUXMT_TEST_CASE("psql array decodes into containers", "[psql]") {
    CHECK(flux::decode<std::vector<int>>(read(int4_array_oid, "{1,2,3}")) == std::vector<int>{ 1, 2, 3 });
    CHECK(flux::decode<std::vector<ers::maybe<int>>>(read(int4_array_oid, "{1,NULL}"))
        == std::vector<ers::maybe<int>>{ 1, ers::none });
    CHECK(flux::decode<std::vector<std::string>>(read(text_array_oid, R"({a,"b c"})"))
        == std::vector<std::string>{ "a", "b c" });
    CHECK_FALSE(flux::maybe_decode<std::vector<int>>(read(int4_array_oid, "{1,NULL}")));
}

FLUXMT_TEST_CASE("psql array of more than one dimension stays text", "[psql]") {
    CHECK(read(int4_array_oid, "{{1,2},{3,4}}") == flux::Value("{{1,2},{3,4}}"s));
    CHECK(read(int4_array_oid, "[0:1]={1,2}") == flux::Value("[0:1]={1,2}"s));
    CHECK_FALSE(flux::maybe_decode<std::vector<int>>(read(int4_array_oid, "{{1,2},{3,4}}")));
}

FLUXMT_TEST_CASE("psql array with a broken body is malformed", "[psql]") {
    CHECK(failure(int4_array_oid, "{1,2") == flux::EReadError::MalformedCell);
    CHECK(failure(int4_array_oid, "{1,}") == flux::EReadError::MalformedCell);
    CHECK(failure(int4_array_oid, "{1,x}") == flux::EReadError::MalformedCell);
    CHECK(failure(text_array_oid, R"({"abc})") == flux::EReadError::MalformedCell);
    CHECK(failure(int4_array_oid, "1,2") == flux::EReadError::MalformedCell);
}
