// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <string>
#include <vector>

// ers
#include <erslib/contrib/json.hpp>
#include <erslib/core/type/maybe.hpp>

// fluxmt
#include <fluxmt/core.hpp>
#include <fluxmt/core/traits/json.hpp>

// test
#include "support/test_case.hpp"


using utl::operator""_json;


// Details ---------------------------------------------------------------------

namespace {
    flux::Value text_cell(std::string text) {
        return flux::Value(std::move(text));
    }

    flux::Value tagged_cell(std::string type, std::string text) {
        return flux::Value(flux::custom_value_t { .type = std::move(type), .text = std::move(text) });
    }

    std::string minimized(const utl::Json& json) {
        return json.to_string(utl::EFormat::Minimized);
    }
}


// Encode ----------------------------------------------------------------------

FLUXMT_TEST_CASE("json encodes as minimized text with the json tag", "[json]") {
    const auto cell = flux::encode(R"({ "a" : [ 1, 2, 3 ] })"_json);

    const auto* custom = cell.get_if<flux::custom_value_t>();

    REQUIRE(custom);
    CHECK(custom->type == "json");
    CHECK(custom->text == R"({"a":[1,2,3]})");
}

FLUXMT_TEST_CASE("ordered json encodes its keys in order", "[json]") {
    const auto cell = flux::encode(utl::from_string<utl::OrderedJson>(R"({"b":2,"a":1})"));

    const auto* custom = cell.get_if<flux::custom_value_t>();

    REQUIRE(custom);
    CHECK(custom->text == R"({"a":1,"b":2})");
}


// Decode ----------------------------------------------------------------------

FLUXMT_TEST_CASE("json decodes from a string, a json cell and a jsonb cell", "[json]") {
    const std::string text = R"({"a":[1,2,3]})";

    CHECK(minimized(flux::decode<utl::Json>(text_cell(text))) == text);
    CHECK(minimized(flux::decode<utl::Json>(tagged_cell("json", text))) == text);
    CHECK(minimized(flux::decode<utl::Json>(tagged_cell("jsonb", text))) == text);
}

FLUXMT_TEST_CASE("json takes a scalar document", "[json]") {
    CHECK(flux::decode<utl::Json>(text_cell("42")).is_integral());
    CHECK(flux::decode<utl::Json>(text_cell("\"x\"")).is_string());
    CHECK(flux::decode<utl::Json>(text_cell("null")).is_null());
}

FLUXMT_TEST_CASE("json survives a round trip through a value", "[json]") {
    const auto json = R"({"a":[1,2,{"b":true}],"c":null})"_json;

    CHECK(minimized(flux::decode<utl::Json>(flux::encode(json))) == minimized(json));
}

FLUXMT_TEST_CASE("ordered json decodes too", "[json]") {
    const auto json = flux::decode<utl::OrderedJson>(text_cell(R"({"b":2,"a":1})"));

    CHECK(json.to_string(utl::EFormat::Minimized) == R"({"a":1,"b":2})");
}


// Errors ----------------------------------------------------------------------

FLUXMT_TEST_CASE("json refuses what is not a document", "[json]") {
    const auto null = flux::try_decode<utl::Json>(flux::Value {});

    REQUIRE_FALSE(null);
    CHECK(null.error().code() == flux::EReadError::NullValue);

    const auto number = flux::try_decode<utl::Json>(flux::Value(5));

    REQUIRE_FALSE(number);
    CHECK(number.error().code() == flux::EReadError::TypeMismatch);

    const auto other = flux::try_decode<utl::Json>(tagged_cell("numeric", "1.5"));

    REQUIRE_FALSE(other);
    CHECK(other.error().code() == flux::EReadError::TypeMismatch);
}

FLUXMT_TEST_CASE("json says malformed for a text that does not parse", "[json]") {
    for (const auto* text : { "{oops", "", "[1,", "{\"a\":}" }) {
        INFO(text);

        const auto r = flux::try_decode<utl::Json>(text_cell(text));

        REQUIRE_FALSE(r);
        CHECK(r.error().code() == flux::EReadError::MalformedCell);
    }

    CHECK_THROWS_AS(flux::decode<utl::Json>(text_cell("{oops")), ers::conversion_error);
    CHECK_FALSE(flux::maybe_decode<utl::Json>(text_cell("{oops")));
}


// Containers ------------------------------------------------------------------

FLUXMT_TEST_CASE("json reads as maybe and as a vector", "[json]") {
    CHECK_FALSE(flux::decode<ers::maybe<utl::Json>>(flux::Value {}));

    const auto some = flux::decode<ers::maybe<utl::Json>>(text_cell("[1]"));

    REQUIRE(some);
    CHECK(minimized(*some) == "[1]");

    const auto many = flux::decode<std::vector<utl::Json>>(flux::Value(flux::value_array_t { text_cell("1"), text_cell("[2]") }));

    REQUIRE(many.size() == 2);
    CHECK(minimized(many[0]) == "1");
    CHECK(minimized(many[1]) == "[2]");

    const auto cell = flux::encode(std::vector<utl::Json> { 1, R"({"a":1})"_json });

    REQUIRE(cell.get_if<flux::value_array_t>());
    CHECK(cell.get_if<flux::value_array_t>()->size() == 2);
}
