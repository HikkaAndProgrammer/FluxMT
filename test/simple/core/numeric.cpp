// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <array>
#include <cmath>
#include <limits>
#include <string>
#include <string_view>
#include <system_error>

// ers
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core.hpp>

// test
#include "support/test_case.hpp"


// Details ---------------------------------------------------------------------

namespace {
    constexpr auto i64_max = std::numeric_limits<ers::i64>::max();
    constexpr auto i64_min = std::numeric_limits<ers::i64>::min();
    constexpr auto u64_max = std::numeric_limits<ers::u64>::max();

    flux::numeric_t parsed(std::string_view text) {
        auto number = flux::maybe_numeric(text);

        REQUIRE(number);
        return *number;
    }

    flux::Value text(std::string what) {
        return flux::Value(std::move(what));
    }

    flux::Value tagged(std::string what) {
        return flux::Value(flux::custom_value_t { .type = "numeric", .text = std::move(what) });
    }

    template<typename T>
    std::error_code code_of(const ers::Result<T>& result) {
        REQUIRE_FALSE(result);
        return result.error().code();
    }
}


// Parsing and printing --------------------------------------------------------

FLUXMT_TEST_CASE("numeric keeps the scale it was written with", "[core]") {
    const auto price = parsed("12.50");

    CHECK(price.digits == "1250");
    CHECK(price.scale == 2);
    CHECK_FALSE(price.negative);
    CHECK(price.type == flux::ENumericType::Finite);

    CHECK(flux::to_text(price) == "12.50");
    CHECK(flux::to_text(parsed("0.00")) == "0.00");
    CHECK(flux::to_text(parsed("0.005")) == "0.005");
    CHECK(flux::to_text(parsed("-0.5")) == "-0.5");
    CHECK(flux::to_text(parsed("-12.0500")) == "-12.0500");
}

FLUXMT_TEST_CASE("numeric normalizes leading zeros, signs and bare fractions", "[core]") {
    CHECK(flux::to_text(parsed("007")) == "7");
    CHECK(flux::to_text(parsed("+7")) == "7");
    CHECK(flux::to_text(parsed(".5")) == "0.5");
    CHECK(flux::to_text(parsed("5.")) == "5");

    CHECK_FALSE(parsed("-0").negative);
    CHECK_FALSE(parsed("-0.00").negative);
    CHECK(parsed("-0.00").scale == 2);
}

FLUXMT_TEST_CASE("numeric refuses text that is not a plain decimal", "[core]") {
    constexpr std::array bad {
        "", "-", "+", ".", "abc", "1e3", "1.2.3", "--1", " 1", "1 ", "0x10", "Inf", "NaNx", "xInfinity", "++Infinity", "1,5",
    };

    for (const std::string_view text : bad)
        CHECK_FALSE(flux::maybe_numeric(text));
}

FLUXMT_TEST_CASE("numeric knows NaN and both infinities", "[core]") {
    const auto nan = parsed("NaN");
    CHECK(nan.type == flux::ENumericType::NaN);
    CHECK(flux::to_text(nan) == "NaN");

    const auto up = parsed("Infinity");
    CHECK(up.type == flux::ENumericType::Infinity);
    CHECK_FALSE(up.negative);
    CHECK(flux::to_text(up) == "Infinity");
    CHECK_FALSE(parsed("+Infinity").negative);

    const auto down = parsed("-Infinity");
    CHECK(down.type == flux::ENumericType::Infinity);
    CHECK(down.negative);
    CHECK(flux::to_text(down) == "-Infinity");
}

FLUXMT_TEST_CASE("numeric is built from integer units and a scale", "[core]") {
    CHECK(flux::to_text(flux::to_numeric(ers::i64 { -1250 }, 2)) == "-12.50");
    CHECK(flux::to_text(flux::to_numeric(ers::i64 { -5 }, 2)) == "-0.05");
    CHECK(flux::to_text(flux::to_numeric(ers::i64 { 0 }, 2)) == "0.00");
    CHECK(flux::to_text(flux::to_numeric(ers::u64 { 5 })) == "5");
    CHECK(flux::to_text(flux::to_numeric(u64_max)) == "18446744073709551615");
    CHECK(flux::to_text(flux::to_numeric(i64_min, 0)) == "-9223372036854775808");
    CHECK(flux::to_numeric(ers::i64 { 5 }, 0) == parsed("5"));
}


// Integers --------------------------------------------------------------------

FLUXMT_TEST_CASE("numeric converts to integer units at a given scale", "[core]") {
    CHECK(flux::to_i64(parsed("12.50"), 2) == 1250);
    CHECK(flux::to_i64(parsed("12.5"), 2) == 1250);
    CHECK(flux::to_i64(parsed("12"), 2) == 1200);
    CHECK(flux::to_i64(parsed("12.00"), 0) == 12);
    CHECK(flux::to_i64(parsed("-12.50"), 2) == -1250);
    CHECK(flux::to_i64(parsed("0.00")) == 0);
    CHECK(flux::to_i64(parsed("9223372036854775807")) == i64_max);
    CHECK(flux::to_i64(parsed("-9223372036854775808")) == i64_min);
}

FLUXMT_TEST_CASE("numeric never rounds when it converts to units", "[core]") {
    CHECK(code_of(flux::try_i64(parsed("12.50"))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_i64(parsed("12.505"), 2)) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_i64(parsed("0.5"))) == flux::EReadError::OutOfRange);
    CHECK(flux::try_i64(parsed("12.5000"), 2).value() == 1250);
}

FLUXMT_TEST_CASE("numeric refuses units that do not fit 64 bits", "[core]") {
    CHECK(code_of(flux::try_i64(parsed("9223372036854775808"))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_i64(parsed("-9223372036854775809"))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_i64(parsed("99999999999999999999"))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_i64(parsed("1"), 40)) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_i64(parsed("1"), -1)) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_i64(parsed("NaN"))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_i64(parsed("Infinity"))) == flux::EReadError::OutOfRange);
}

FLUXMT_TEST_CASE("numeric converts to unsigned units", "[core]") {
    CHECK(flux::to_u64(parsed("18446744073709551615")) == u64_max);
    CHECK(flux::to_u64(parsed("12.50"), 2) == 1250);
    CHECK(flux::to_u64(parsed("-0")) == 0);

    CHECK(code_of(flux::try_u64(parsed("-1"))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_u64(parsed("18446744073709551616"))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_u64(parsed("1.5"))) == flux::EReadError::OutOfRange);
}

FLUXMT_TEST_CASE("numeric integer forms agree on success and failure", "[core]") {
    CHECK(flux::maybe_i64(parsed("12.50"), 2) == ers::maybe<ers::i64>(1250));
    CHECK_FALSE(flux::maybe_i64(parsed("1.5")));
    CHECK_THROWS(flux::to_i64(parsed("1.5")));

    CHECK(flux::maybe_u64(parsed("7")) == ers::maybe<ers::u64>(7));
    CHECK_FALSE(flux::maybe_u64(parsed("-7")));
    CHECK_THROWS(flux::to_u64(parsed("-7")));
}


// Floats ----------------------------------------------------------------------

FLUXMT_TEST_CASE("numeric converts to floats", "[core]") {
    CHECK(flux::to_f64(parsed("12.5")) == 12.5);
    CHECK(flux::to_f64(parsed("-0.25")) == -0.25);
    CHECK(flux::to_f64(parsed("0.1")) == 0.1);
    CHECK(flux::to_f64(parsed("1234567890123456789")) == 1234567890123456789.0);

    CHECK(std::isnan(flux::to_f64(parsed("NaN"))));
    CHECK(flux::to_f64(parsed("Infinity")) == std::numeric_limits<double>::infinity());
    CHECK(flux::to_f64(parsed("-Infinity")) == -std::numeric_limits<double>::infinity());

    CHECK(flux::try_f64(parsed("2.5")).value() == 2.5);
    CHECK(flux::maybe_f64(parsed("2.5")) == ers::maybe<double>(2.5));
}


// Value traits ----------------------------------------------------------------

FLUXMT_TEST_CASE("numeric is carried as a tagged text cell", "[core]") {
    CHECK(flux::encode(parsed("12.50")) == tagged("12.50"));
    CHECK(flux::encode(parsed("-0.0050")) == tagged("-0.0050"));
    CHECK(flux::encode(parsed("NaN")) == tagged("NaN"));

    const auto number = parsed("-0.0050");

    CHECK(flux::decode<flux::numeric_t>(flux::encode(number)) == number);
}

FLUXMT_TEST_CASE("numeric decodes from tagged text, text and integers", "[core]") {
    CHECK(flux::decode<flux::numeric_t>(tagged("7.25")) == parsed("7.25"));
    CHECK(flux::decode<flux::numeric_t>(text("7.25")) == parsed("7.25"));
    CHECK(flux::decode<flux::numeric_t>(flux::Value(ers::i64 { -5 })) == parsed("-5"));
    CHECK(flux::decode<flux::numeric_t>(flux::Value(ers::u64 { 5 })) == parsed("5"));
}

FLUXMT_TEST_CASE("numeric refuses cells that are not numbers", "[core]") {
    CHECK(code_of(flux::try_decode<flux::numeric_t>(text("abc"))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<flux::numeric_t>(tagged("abc"))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<flux::numeric_t>(flux::Value(true))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<flux::numeric_t>(flux::Value(1.5))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<flux::numeric_t>(flux::Value())) == flux::EReadError::NullValue);
}

FLUXMT_TEST_CASE("numeric cells read into plain numbers and text", "[core]") {
    const auto cell = flux::encode(parsed("12.50"));

    CHECK(flux::decode<double>(cell) == 12.5);
    CHECK(flux::decode<std::string>(cell) == "12.50");
    CHECK(code_of(flux::try_decode<int>(cell)) == flux::EReadError::OutOfRange);

    CHECK(flux::decode<int>(flux::encode(parsed("12"))) == 12);
    CHECK(flux::decode<ers::u64>(flux::encode(parsed("12"))) == 12);
}
