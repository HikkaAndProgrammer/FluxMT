// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <string>
#include <utility>
#include <vector>

// ers
#include <erslib/contrib/json.hpp>
#include <erslib/core/type/general.hpp>
#include <erslib/core/type/maybe.hpp>

// fluxmt
#include <fluxmt/core.hpp>

// test
#include "support/test_case.hpp"


// Details ---------------------------------------------------------------------

namespace {
    struct [[=utl::json_object, =flux::jsonb]] utm_t {
        std::string source;
        ers::maybe<std::string> campaign;
        std::vector<ers::i64> steps;
    };

    struct [[=utl::json_object]] plain_t {
        std::string name;
    };

    flux::Value text_cell(std::string text) {
        return flux::Value(std::move(text));
    }

    flux::Value tagged_cell(std::string type, std::string text) {
        return flux::Value(flux::custom_value_t { .type = std::move(type), .text = std::move(text) });
    }
}


// Compile-time checks ---------------------------------------------------------

static_assert(flux::impl::IsJsonbColumn<utm_t>);
static_assert(!flux::impl::IsJsonbColumn<plain_t>);
static_assert(!flux::impl::IsJsonbColumn<std::string>);
static_assert(!flux::impl::IsJsonbColumn<int>);
static_assert(!flux::impl::IsJsonbColumn<utl::Json>);

static_assert(flux::impl::HasEncoder<utm_t>);
static_assert(flux::impl::HasDecoder<utm_t>);
static_assert(!flux::impl::HasEncoder<plain_t>);


// Tests -----------------------------------------------------------------------

FLUXMT_TEST_CASE("jsonb struct encodes as a json cell", "[core]") {
    const utm_t utm { .source = "mail", .campaign = ers::none, .steps = { 1, 2 } };

    const auto cell = flux::encode(utm);
    const auto* custom = cell.get_if<flux::custom_value_t>();

    REQUIRE(custom);
    CHECK(custom->type == "json");

    const auto json = utl::from_string(custom->text);

    CHECK(json.at("source").as<utl::String>() == "mail");
    CHECK(json.at("steps").as<utl::Array>().size() == 2);
}

FLUXMT_TEST_CASE("jsonb struct decodes from a jsonb cell and from a string", "[core]") {
    const std::string text = R"({"source":"ads","campaign":"spring","steps":[3]})";

    for (const auto& cell : { tagged_cell("jsonb", text), tagged_cell("json", text), text_cell(text) }) {
        const auto utm = flux::decode<utm_t>(cell);

        CHECK(utm.source == "ads");
        REQUIRE(utm.campaign.has_value());
        CHECK(*utm.campaign == "spring");
        CHECK(utm.steps == std::vector<ers::i64> { 3 });
    }
}

FLUXMT_TEST_CASE("jsonb struct survives a round trip through a value", "[core]") {
    const utm_t utm { .source = "x", .campaign = std::string("y"), .steps = { 5, 6, 7 } };

    const auto back = flux::decode<utm_t>(flux::encode(utm));

    CHECK(back.source == "x");
    CHECK(back.campaign == std::string("y"));
    CHECK(back.steps == utm.steps);
}

FLUXMT_TEST_CASE("jsonb struct leaves an omitted optional empty", "[core]") {
    const auto utm = flux::decode<utm_t>(text_cell(R"({"source":"s","steps":[]})"));

    CHECK(utm.source == "s");
    CHECK_FALSE(utm.campaign.has_value());
    CHECK(utm.steps.empty());
}

FLUXMT_TEST_CASE("jsonb struct refuses what is not a matching document", "[core]") {
    const auto null = flux::try_decode<utm_t>(flux::Value {});

    REQUIRE_FALSE(null);
    CHECK(null.error().code() == flux::EReadError::NullValue);

    const auto number = flux::try_decode<utm_t>(flux::Value(5));

    REQUIRE_FALSE(number);
    CHECK(number.error().code() == flux::EReadError::TypeMismatch);

    const auto malformed = flux::try_decode<utm_t>(text_cell("{oops"));

    REQUIRE_FALSE(malformed);
    CHECK(malformed.error().code() == flux::EReadError::MalformedCell);

    CHECK_FALSE(flux::try_decode<utm_t>(text_cell(R"({"campaign":"x"})")));
    CHECK_FALSE(flux::maybe_decode<utm_t>(text_cell(R"({"campaign":"x"})")));
    CHECK_THROWS_AS(flux::decode<utm_t>(text_cell(R"({"source":5})")), ers::conversion_error);
}

FLUXMT_TEST_CASE("jsonb struct reads as maybe", "[core]") {
    const auto none = flux::decode<ers::maybe<utm_t>>(flux::Value {});

    CHECK_FALSE(none.has_value());

    const auto some = flux::decode<ers::maybe<utm_t>>(text_cell(R"({"source":"s","steps":[]})"));

    REQUIRE(some.has_value());
    CHECK(some->source == "s");
}
