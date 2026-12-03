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

    struct pair_t {
        int a;
        int b;
    };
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

FLUXMT_TEST_CASE("valkey live: lists and hashes read through with_query", "[valkey]") {
    Sandbox sb;
    const auto list = sb.key("list");
    const auto hash = sb.key("hash");

    sb.run({ "RPUSH", list, 1, 2, 3 });
    sb.run({ "HSET", hash, "a", 1, "b", 2 });

    CHECK(flux::with_query(sb.db(), vk::command("LRANGE", list, 0, -1)).read<std::vector<int>>()
        == std::vector<int>{ 1, 2, 3 });

    CHECK(flux::with_query(sb.db(), vk::command("HGETALL", hash)).read<std::map<std::string, int>>()
        == std::map<std::string, int>{ { "a", 1 }, { "b", 2 } });

    const auto both = flux::with_query(sb.db(), vk::command("HGETALL", hash)).read<pair_t>();

    CHECK(both.a == 1);
    CHECK(both.b == 2);

    CHECK_FALSE(flux::with_query(sb.db(), vk::command("HGETALL", sb.key("none"))).read<ers::maybe<pair_t>>());
}

FLUXMT_TEST_CASE("valkey live: a scan reply reads as a cursor and its keys", "[valkey]") {
    Sandbox sb;

    sb.run({ "SET", sb.key("a"), 1 });
    sb.run({ "SET", sb.key("b"), 2 });

    const auto reply = flux::with_query(sb.db(), vk::command("SCAN", 0, "MATCH", sb.key("*"), "COUNT", 1000));
    const auto scan = reply.try_read<std::tuple<ers::u64, std::vector<std::string>>>();

    REQUIRE(scan);

    for (const auto& key : std::get<1>(*scan))
        CHECK(key.starts_with(sb.prefix()));
}
