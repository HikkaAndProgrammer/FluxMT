// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <string>

// ers
#include <erslib/contrib/json.hpp>

// fluxmt
#include <fluxmt/core/traits/json.hpp>
#include <fluxmt/drivers/valkey.hpp>

// test
#include "support/drivers/valkey/live.hpp"
#include "support/test_case.hpp"


using utl::operator""_json;

using std::string_literals::operator ""s;


// Details ---------------------------------------------------------------------

namespace {
    namespace vk = flux::valkey;
    using Sandbox = test::live::Sandbox;

    std::string minimized(const utl::Json& json) {
        return json.to_string(utl::EFormat::Minimized);
    }
}


FLUXMT_TEST_CASE("valkey json is stored as text and read back", "[valkey][json]") {
    Sandbox sb;
    const auto key = sb.key("doc");

    flux::with_query(sb.db(), vk::command("SET", key, R"({"name":"ann","tags":["a","b"]})"_json));

    const auto reply = sb.run({ "GET", key });
    const auto* raw = reply.get_if<std::string>();

    REQUIRE(raw);
    CHECK(raw->contains(R"("name":"ann")"));

    const auto doc = flux::with_query(sb.db(), vk::command("GET", key)).one<utl::Json>();

    CHECK(doc.at("name").as<std::string>() == "ann");
    CHECK(minimized(doc.at("tags")) == R"(["a","b"])");
}

FLUXMT_TEST_CASE("valkey json reads a missing key as none", "[valkey][json]") {
    Sandbox sb;

    const auto doc = flux::with_query(sb.db(), vk::command("GET", sb.key("missing"))).maybe<utl::Json>();

    CHECK_FALSE(doc);
}

FLUXMT_TEST_CASE("valkey json reports a value that is not a document", "[valkey][json]") {
    Sandbox sb;
    const auto key = sb.key("text");

    flux::with_query(sb.db(), vk::command("SET", key, "not json"s));

    const auto r = flux::with_query(sb.db(), vk::command("GET", key)).try_one<utl::Json>();

    REQUIRE_FALSE(r);
    CHECK(r.error().code() == flux::EReadError::MalformedCell);
}
