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


FLUXMT_TEST_CASE("valkey live: replies of every kind", "[valkey]") {
    Sandbox sb;
    const auto key = sb.key("value");
    const auto list = sb.key("list");

    CHECK(sb.run({ "PING" }) == "PONG"s);
    CHECK(sb.run({ "SET", key, "v" }) == "OK"s);
    CHECK(sb.run({ "GET", key }) == "v"s);
    CHECK(sb.run({ "GET", sb.key("missing") }).is_null());
    CHECK(sb.run({ "INCR", sb.key("counter") }) == ers::i64{ 1 });

    sb.run({ "RPUSH", list, "a", "b" });
    CHECK(sb.run({ "LRANGE", list, 0, -1 }) == flux::Value(flux::value_array_t{ "a"s, "b"s }));
}

FLUXMT_TEST_CASE("valkey live: an error reply fails the call", "[valkey]") {
    Sandbox sb;
    const auto key = sb.key("text");
    sb.run({ "SET", key, "not a number" });

    const auto result = flux::try_with_tx(sb.db(), [&](vk::session& s) {
        return s.exec({ "INCR", key });
        }, "incr");

    REQUIRE(!result);
    CHECK(result.error().code() == flux::EDbError::Other);
    CHECK(sb.run({ "GET", key }) == "not a number"s);
}

FLUXMT_TEST_CASE("valkey live: the connection selects the configured database", "[valkey]") {
    Sandbox sb;
    const auto info = sb.run({ "CLIENT", "INFO" });

    REQUIRE(info.get_if<std::string>());
    CHECK(info.get_if<std::string>()->contains(std::format(" db={} ", test::live::require_options().db)));
}

FLUXMT_TEST_CASE("valkey live: an unreachable server is a lost connection", "[valkey]") {
    auto opts = test::live::require_options();
    opts.port = 1;
    opts.connect_timeout = std::chrono::milliseconds(200);

    try {
        vk::connection conn(opts);
        FAIL("connected to port 1");
    }
    catch (const vk::error& e) {
        CHECK(e.kind() == flux::EDbError::ConnectionLost);
    }
}
