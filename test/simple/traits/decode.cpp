// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <system_error>
#include <vector>

// ers
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/result.hpp>
#include <erslib/core/type/uuid.hpp>

// fluxmt
#include <fluxmt/core.hpp>

// test
#include "support/test_case.hpp"


// Details ---------------------------------------------------------------------

namespace {
    namespace chr = std::chrono;

    enum class Color : std::uint8_t { Red = 2 };

    flux::Value text(std::string what) {
        return flux::Value(std::move(what));
    }

    flux::Value integer(ers::i64 what) {
        return flux::Value(what);
    }

    flux::Value unsigned_integer(ers::u64 what) {
        return flux::Value(what);
    }

    flux::Value numeric(std::string what) {
        return flux::Value(flux::custom_value_t { .type = "numeric", .text = std::move(what) });
    }

    template<typename T>
    std::error_code code_of(const ers::Result<T>& result) {
        REQUIRE_FALSE(result);
        return result.error().code();
    }

    const auto day = ers::date_t(chr::year { 2020 } / 2 / 3);
    const auto moment = ers::timestamp_t(day + chr::hours { 4 } + chr::minutes { 5 } + chr::seconds { 6 });
}


// Integers --------------------------------------------------------------------

FLUXMT_TEST_CASE("decode reads integers from every integer cell", "[traits]") {
    CHECK(flux::decode<int>(integer(-7)) == -7);
    CHECK(flux::decode<int>(unsigned_integer(7)) == 7);
    CHECK(flux::decode<ers::u64>(unsigned_integer(18446744073709551615ULL)) == 18446744073709551615ULL);
    CHECK(flux::decode<ers::i64>(unsigned_integer(9223372036854775807ULL)) == std::numeric_limits<ers::i64>::max());
    CHECK(flux::decode<std::uint8_t>(integer(255)) == 255);
    CHECK(flux::decode<std::int8_t>(integer(-128)) == -128);
    CHECK(flux::decode<int>(numeric("12")) == 12);
    CHECK(flux::decode<int>(numeric("12.00")) == 12);
}

FLUXMT_TEST_CASE("decode refuses integers that do not fit", "[traits]") {
    CHECK(code_of(flux::try_decode<std::uint8_t>(integer(256))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_decode<std::uint8_t>(integer(-1))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_decode<std::int8_t>(integer(128))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_decode<ers::i64>(unsigned_integer(9223372036854775808ULL))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_decode<ers::u64>(integer(-1))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_decode<int>(numeric("12.50"))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_decode<int>(numeric("99999999999999999999"))) == flux::EReadError::OutOfRange);
}

FLUXMT_TEST_CASE("decode refuses integers from other cells", "[traits]") {
    CHECK(code_of(flux::try_decode<int>(text("7"))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<int>(flux::Value(1.5))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<int>(flux::Value(true))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<int>(flux::Value(flux::value_bytes_t {}))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<int>(flux::Value())) == flux::EReadError::NullValue);
}


// Floats ----------------------------------------------------------------------

FLUXMT_TEST_CASE("decode reads floats from numbers", "[traits]") {
    CHECK(flux::decode<double>(flux::Value(2.5)) == 2.5);
    CHECK(flux::decode<double>(integer(3)) == 3.0);
    CHECK(flux::decode<double>(unsigned_integer(4)) == 4.0);
    CHECK(flux::decode<double>(numeric("12.5")) == 12.5);
    CHECK(flux::decode<float>(flux::Value(1.5)) == 1.5f);
    CHECK(std::isinf(flux::decode<double>(flux::Value(std::numeric_limits<double>::infinity()))));
    CHECK(std::isnan(flux::decode<double>(flux::Value(std::numeric_limits<double>::quiet_NaN()))));
}

FLUXMT_TEST_CASE("decode refuses floats that are not numbers", "[traits]") {
    CHECK(code_of(flux::try_decode<float>(flux::Value(1e300))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_decode<double>(text("1.5"))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<double>(flux::Value(true))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<double>(flux::Value())) == flux::EReadError::NullValue);
}


// Bool ------------------------------------------------------------------------

FLUXMT_TEST_CASE("decode reads bool from bool and from zero and one", "[traits]") {
    CHECK(flux::decode<bool>(flux::Value(true)));
    CHECK_FALSE(flux::decode<bool>(flux::Value(false)));
    CHECK(flux::decode<bool>(integer(1)));
    CHECK_FALSE(flux::decode<bool>(integer(0)));
    CHECK(flux::decode<bool>(numeric("1")));

    CHECK(code_of(flux::try_decode<bool>(integer(2))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_decode<bool>(integer(-1))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_decode<bool>(text("t"))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<bool>(flux::Value())) == flux::EReadError::NullValue);
}


// Text and bytes --------------------------------------------------------------

FLUXMT_TEST_CASE("decode reads strings and the text of custom cells", "[traits]") {
    CHECK(flux::decode<std::string>(text("hello")) == "hello");
    CHECK(flux::decode<std::string>(flux::Value(flux::custom_value_t { .type = "json", .text = "{}" })) == "{}");
    CHECK(flux::decode<std::string>(numeric("12.50")) == "12.50");

    CHECK(code_of(flux::try_decode<std::string>(integer(1))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<std::string>(flux::Value())) == flux::EReadError::NullValue);
}

FLUXMT_TEST_CASE("decode reads bytes only from bytes", "[traits]") {
    const flux::value_bytes_t blob { std::byte { 0 }, std::byte { 1 }, std::byte { 0xff } };

    CHECK(flux::decode<flux::value_bytes_t>(flux::Value(blob)) == blob);
    CHECK(code_of(flux::try_decode<flux::value_bytes_t>(text("ab"))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<flux::value_bytes_t>(flux::Value())) == flux::EReadError::NullValue);
}


// Dates, timestamps, uuids ----------------------------------------------------

FLUXMT_TEST_CASE("decode reads dates from dates and from ISO text", "[traits]") {
    CHECK(flux::decode<ers::date_t>(flux::Value(day)) == day);
    CHECK(flux::decode<ers::date_t>(text("2020-02-03")) == day);

    CHECK(code_of(flux::try_decode<ers::date_t>(text("2020-13-40"))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<ers::date_t>(integer(20200203))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<ers::date_t>(flux::Value())) == flux::EReadError::NullValue);
}

FLUXMT_TEST_CASE("decode reads timestamps from timestamps and from text without a zone", "[traits]") {
    CHECK(flux::decode<ers::timestamp_t>(flux::Value(moment)) == moment);
    CHECK(flux::decode<ers::timestamp_t>(text("2020-02-03 04:05:06")) == moment);

    CHECK(code_of(flux::try_decode<ers::timestamp_t>(text("yesterday"))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<ers::timestamp_t>(integer(0))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<ers::timestamp_t>(flux::Value())) == flux::EReadError::NullValue);
}

FLUXMT_TEST_CASE("decode reads uuids from uuids and from text", "[traits]") {
    const auto id = ers::to_uuid("123e4567-e89b-12d3-a456-426614174000");

    CHECK(flux::decode<ers::uuid>(flux::Value(id)) == id);
    CHECK(flux::decode<ers::uuid>(text("123e4567-e89b-12d3-a456-426614174000")) == id);

    CHECK(code_of(flux::try_decode<ers::uuid>(text("not a uuid"))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<ers::uuid>(integer(1))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<ers::uuid>(flux::Value())) == flux::EReadError::NullValue);
}


// Enums, optionals, arrays, whole cells ---------------------------------------

FLUXMT_TEST_CASE("decode reads enums through their integer", "[traits]") {
    CHECK(flux::decode<Color>(integer(2)) == Color::Red);

    CHECK(code_of(flux::try_decode<Color>(integer(300))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_decode<Color>(text("Red"))) == flux::EReadError::TypeMismatch);
}

FLUXMT_TEST_CASE("decode maybe is empty for NULL and strict for the rest", "[traits]") {
    CHECK_FALSE(flux::decode<ers::maybe<int>>(flux::Value()));
    CHECK(flux::decode<ers::maybe<int>>(integer(5)) == ers::maybe<int>(5));
    CHECK(code_of(flux::try_decode<ers::maybe<int>>(text("x"))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<ers::maybe<std::uint8_t>>(integer(300))) == flux::EReadError::OutOfRange);
}

FLUXMT_TEST_CASE("decode reads arrays element by element", "[traits]") {
    CHECK(flux::decode<std::vector<int>>(flux::Value(flux::value_array_t { 1, 2, 3 })) == std::vector<int> { 1, 2, 3 });
    CHECK(flux::decode<std::vector<int>>(flux::Value(flux::value_array_t {})).empty());
    CHECK(flux::decode<std::vector<ers::maybe<int>>>(flux::Value(flux::value_array_t { integer(1), flux::Value() }))
        == std::vector<ers::maybe<int>> { 1, ers::none });
}

FLUXMT_TEST_CASE("decode of an array names the element that failed", "[traits]") {
    const auto bad = flux::try_decode<std::vector<int>>(flux::Value(flux::value_array_t { integer(1), text("x") }));

    CHECK(code_of(bad) == flux::EReadError::TypeMismatch);
    CHECK(bad.error().to_string().contains("element 1"));

    CHECK(code_of(flux::try_decode<std::vector<int>>(integer(1))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<std::vector<int>>(flux::Value())) == flux::EReadError::NullValue);
}

FLUXMT_TEST_CASE("decode of Value and custom values keeps the cell", "[traits]") {
    CHECK(flux::decode<flux::Value>(integer(5)) == integer(5));
    CHECK(flux::decode<flux::Value>(flux::Value()).is_null());

    const flux::custom_value_t custom { .type = "money", .text = "250" };

    CHECK(flux::decode<flux::custom_value_t>(flux::Value(custom)) == custom);
    CHECK(code_of(flux::try_decode<flux::custom_value_t>(text("250"))) == flux::EReadError::TypeMismatch);
}


// Forms and messages ----------------------------------------------------------

FLUXMT_TEST_CASE("decode forms agree on success", "[traits]") {
    const auto cell = integer(5);

    CHECK(flux::decode<int>(cell) == 5);
    CHECK(flux::try_decode<int>(cell).value() == 5);
    CHECK(flux::maybe_decode<int>(cell) == ers::maybe<int>(5));
}

FLUXMT_TEST_CASE("decode forms agree on failure", "[traits]") {
    const auto cell = text("abc");

    CHECK_THROWS(flux::decode<int>(cell));
    CHECK(code_of(flux::try_decode<int>(cell)) == flux::EReadError::TypeMismatch);
    CHECK_FALSE(flux::maybe_decode<int>(cell));

    CHECK_THROWS(flux::decode<std::uint8_t>(integer(300)));
    CHECK(code_of(flux::try_decode<std::uint8_t>(integer(300))) == flux::EReadError::OutOfRange);
    CHECK_FALSE(flux::maybe_decode<std::uint8_t>(integer(300)));

    CHECK_THROWS(flux::decode<int>(flux::Value()));
    CHECK_FALSE(flux::maybe_decode<int>(flux::Value()));
}

FLUXMT_TEST_CASE("decode errors say what was wanted and what came", "[traits]") {
    const auto text_error = flux::try_decode<int>(text("abc")).error().to_string();

    CHECK(text_error.contains("integer"));
    CHECK(text_error.contains("abc"));

    const auto null_error = flux::try_decode<int>(flux::Value()).error().to_string();

    CHECK(null_error.contains("integer"));
    CHECK(null_error.contains("null"));

    const auto range_error = flux::try_decode<std::uint8_t>(integer(300)).error().to_string();

    CHECK(range_error.contains("300"));
}

FLUXMT_TEST_CASE("encode forms agree on success", "[traits]") {
    CHECK(flux::encode(5) == integer(5));
    CHECK(flux::try_encode(5).value() == integer(5));
    CHECK(flux::maybe_encode(5) == ers::maybe<flux::Value>(integer(5)));

    CHECK(flux::encode(ers::maybe<int> {}).is_null());
    CHECK(flux::try_encode(std::vector<int> { 1, 2 }).value() == flux::Value(flux::value_array_t { 1, 2 }));
}
