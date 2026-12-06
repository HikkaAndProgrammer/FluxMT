// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <string>

// ers
#include <erslib/core/type/maybe.hpp>

// fluxmt
#include <fluxmt/core.hpp>

// test
#include "support/test_case.hpp"


FLUXMT_TEST_CASE("tsvector keeps its text", "[core]") {
    CHECK(flux::tsvector().empty());

    const auto vector = flux::tsvector::from_text("'a':1 'b':2");

    CHECK_FALSE(vector.empty());
    CHECK(vector.text() == "'a':1 'b':2");
    CHECK(vector == flux::tsvector::from_text("'a':1 'b':2"));
    CHECK_FALSE(vector == flux::tsvector());
}

FLUXMT_TEST_CASE("tsvector encodes as a string", "[core]") {
    const auto cell = flux::encode(flux::tsvector::from_text("'a':1"));

    CHECK(cell == flux::Value(std::string("'a':1")));
}

FLUXMT_TEST_CASE("tsvector decodes from a string", "[core]") {
    const auto vector = flux::decode<flux::tsvector>(flux::Value(std::string("'a':1 'b':2")));

    CHECK(vector.text() == "'a':1 'b':2");
}

FLUXMT_TEST_CASE("tsvector survives a round trip through a value", "[core]") {
    const auto vector = flux::tsvector::from_text("'x':3");

    CHECK(flux::decode<flux::tsvector>(flux::encode(vector)) == vector);
}

FLUXMT_TEST_CASE("tsvector refuses what is not a string", "[core]") {
    const auto null = flux::try_decode<flux::tsvector>(flux::Value {});

    REQUIRE_FALSE(null);
    CHECK(null.error().code() == flux::EReadError::NullValue);

    const auto number = flux::try_decode<flux::tsvector>(flux::Value(5));

    REQUIRE_FALSE(number);
    CHECK(number.error().code() == flux::EReadError::TypeMismatch);

    CHECK_FALSE(flux::maybe_decode<flux::tsvector>(flux::Value(5)));
}

FLUXMT_TEST_CASE("tsvector reads as maybe", "[core]") {
    const auto none = flux::decode<ers::maybe<flux::tsvector>>(flux::Value {});

    CHECK_FALSE(none.has_value());

    const auto some = flux::decode<ers::maybe<flux::tsvector>>(flux::Value(std::string("'a':1")));

    REQUIRE(some.has_value());
    CHECK(some->text() == "'a':1");
}
