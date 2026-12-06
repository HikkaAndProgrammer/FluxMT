// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <chrono>
#include <format>
#include <stdexcept>
#include <string>

// fluxmt
#include <fluxmt/drivers/valkey.hpp>

// test
#include "support/drivers/valkey/live.hpp"
#include "support/test_case.hpp"


using std::string_literals::operator ""s;


// Details ---------------------------------------------------------------------

namespace {
    namespace vk = flux::valkey;
    using Sandbox = test::live::Sandbox;
}


FLUXMT_TEST_CASE("valkey with_query runs a command through the pool", "[valkey]") {
    Sandbox sb;
    const auto key = sb.key("value");

    CHECK(flux::with_query(sb.db(), vk::command("SET", key, "v")).native().value == "OK"s);
    CHECK(flux::with_query(sb.db(), vk::command("GET", key)).native().value == "v"s);
}

FLUXMT_TEST_CASE("valkey with_query runs a raw statement as it is", "[valkey]") {
    Sandbox sb;
    const auto key = sb.key("hash");

    flux::with_query(sb.db(), flux::statement_t { .text = "HSET $1 name $2", .params = { key, "alice"s } });

    CHECK(sb.run({ "HGET", key, "name" }) == "alice"s);
}

FLUXMT_TEST_CASE("valkey with_query inside a session", "[valkey]") {
    Sandbox sb;
    const auto key = sb.key("counter");

    const auto value = flux::with_tx(sb.db(), [&](vk::session& s) {
        flux::with_query(s, vk::command("INCR", key));
        return flux::with_query(s, vk::command("INCR", key));
        });

    CHECK(value.native().value == ers::i64{ 2 });
}

FLUXMT_TEST_CASE("valkey try_with_query returns a Result", "[valkey]") {
    Sandbox sb;
    const auto key = sb.key("text");
    sb.run({ "SET", key, "text" });

    const auto fine = flux::try_with_query(sb.db(), vk::command("GET", key), "get");

    REQUIRE(fine);
    CHECK((*fine).native().value == "text"s);

    const auto failed = flux::try_with_query(sb.db(), vk::command("INCR", key), "incr");

    REQUIRE(!failed);
    CHECK(failed.error().code() == flux::EDbError::Other);
}
