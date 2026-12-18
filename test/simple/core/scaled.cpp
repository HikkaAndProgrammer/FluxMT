// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <string>
#include <system_error>

// ers
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core.hpp>
#include <fluxmt/core/scaled.hpp>

// test
#include "support/test_case.hpp"


// Details ---------------------------------------------------------------------

namespace {
    using cents_t = flux::scaled_t<2>;
    using price_t = flux::decimal_t<2>;

    flux::Value text(std::string what) {
        return flux::Value(std::move(what));
    }

    flux::Value integer(ers::i64 what) {
        return flux::Value(what);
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


// scaled_t --------------------------------------------------------------------

FLUXMT_TEST_CASE("scaled integer is carried as its units", "[core]") {
    CHECK(flux::encode(cents_t { .units = 1250 }) == integer(1250));
    CHECK(flux::encode(cents_t { .units = -5 }) == integer(-5));

    CHECK(flux::decode<cents_t>(integer(1250)).units == 1250);
    CHECK(flux::decode<cents_t>(flux::Value(ers::u64 { 7 })).units == 7);
}

FLUXMT_TEST_CASE("scaled integer refuses everything but integers", "[core]") {
    CHECK(code_of(flux::try_decode<cents_t>(flux::Value(ers::u64 { 18446744073709551615ULL }))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_decode<cents_t>(text("12.50"))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<cents_t>(flux::Value(1.5))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<cents_t>(flux::Value())) == flux::EReadError::NullValue);
}

FLUXMT_TEST_CASE("scaled integers compare by units", "[core]") {
    CHECK(cents_t { .units = 1 } < cents_t { .units = 2 });
    CHECK(cents_t { .units = 2 } == cents_t { .units = 2 });
}


// decimal_t -------------------------------------------------------------------

FLUXMT_TEST_CASE("decimal is carried as an exact numeric", "[core]") {
    CHECK(flux::encode(price_t { .units = 1250 }) == tagged("12.50"));
    CHECK(flux::encode(price_t { .units = -5 }) == tagged("-0.05"));
    CHECK(flux::encode(price_t { .units = 0 }) == tagged("0.00"));
    CHECK(flux::encode(flux::decimal_t<0> { .units = 7 }) == tagged("7"));
}

FLUXMT_TEST_CASE("decimal reads units at its scale", "[core]") {
    CHECK(flux::decode<price_t>(tagged("12.50")).units == 1250);
    CHECK(flux::decode<price_t>(tagged("12.5")).units == 1250);
    CHECK(flux::decode<price_t>(text("12.5")).units == 1250);
    CHECK(flux::decode<price_t>(tagged("-0.05")).units == -5);
    CHECK(flux::decode<price_t>(integer(7)).units == 700);
    CHECK(flux::decode<flux::decimal_t<0>>(text("5.0")).units == 5);
}

FLUXMT_TEST_CASE("decimal never rounds and never overflows", "[core]") {
    CHECK(code_of(flux::try_decode<price_t>(text("12.505"))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_decode<flux::decimal_t<0>>(text("5.5"))) == flux::EReadError::OutOfRange);

    CHECK(flux::decode<price_t>(text("92233720368547758.07")).units == 9223372036854775807LL);
    CHECK(code_of(flux::try_decode<price_t>(text("92233720368547758.08"))) == flux::EReadError::OutOfRange);
    CHECK(code_of(flux::try_decode<price_t>(text("NaN"))) == flux::EReadError::OutOfRange);
}

FLUXMT_TEST_CASE("decimal refuses cells that are not numbers", "[core]") {
    CHECK(code_of(flux::try_decode<price_t>(text("abc"))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<price_t>(flux::Value(1.5))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<price_t>(flux::Value(true))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(flux::try_decode<price_t>(flux::Value())) == flux::EReadError::NullValue);
}

FLUXMT_TEST_CASE("decimal survives a round trip", "[core]") {
    for (const ers::i64 units : { ers::i64 { 0 }, ers::i64 { 1 }, ers::i64 { -1 }, ers::i64 { 1250 }, ers::i64 { -987654321 } })
        CHECK(flux::decode<price_t>(flux::encode(price_t { .units = units })).units == units);
}
