// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <map>
#include <string>
#include <tuple>
#include <vector>

// ers
#include <erslib/core/type/maybe.hpp>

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


FLUXMT_TEST_CASE("valkey live: replies read into numbers", "[valkey]") {
    Sandbox sb;
    const auto counter = sb.key("counter");

    sb.run({ "SET", counter, 41 });

    CHECK(vk::read_scalar<int>(sb.run({ "GET", counter })) == 41);
    CHECK(vk::read_scalar<int>(sb.run({ "INCR", counter })) == 42);
    CHECK(vk::read_scalar<ers::u64>(sb.run({ "GET", counter })) == 42);
    CHECK(vk::read_scalar<bool>(sb.run({ "EXISTS", counter })));
    CHECK(vk::read_scalar<double>(sb.run({ "INCRBYFLOAT", counter, 0.5 })) == 42.5);
}

FLUXMT_TEST_CASE("valkey live: a missing key is nil", "[valkey]") {
    Sandbox sb;
    const auto missing = vk::try_read_scalar<std::string>(sb.run({ "GET", sb.key("missing") }));

    REQUIRE_FALSE(missing);
    CHECK(missing.error().code() == flux::EReadError::NullValue);
    CHECK_FALSE(vk::read_scalar<ers::maybe<std::string>>(sb.run({ "GET", sb.key("missing") })));
}

FLUXMT_TEST_CASE("valkey live: lists and hashes read into containers", "[valkey]") {
    Sandbox sb;
    const auto list = sb.key("list");
    const auto hash = sb.key("hash");

    sb.run({ "RPUSH", list, 1, 2, 3 });
    sb.run({ "HSET", hash, "a", 1, "b", 2 });

    CHECK(vk::read_list<int>(sb.run({ "LRANGE", list, 0, -1 })) == std::vector<int>{ 1, 2, 3 });
    CHECK(vk::read_hash<int>(sb.run({ "HGETALL", hash })) == std::map<std::string, int>{ { "a", 1 }, { "b", 2 } });
}

FLUXMT_TEST_CASE("valkey live: a scan reply reads as a cursor and its keys", "[valkey]") {
    Sandbox sb;

    sb.run({ "SET", sb.key("a"), 1 });
    sb.run({ "SET", sb.key("b"), 2 });

    const auto scan = vk::try_read_tuple<ers::u64, std::vector<std::string>>(
        sb.run({ "SCAN", 0, "MATCH", sb.key("*"), "COUNT", 1000 }));

    REQUIRE(scan);

    for (const auto& key : std::get<1>(*scan))
        CHECK(key.starts_with(sb.prefix()));
}
