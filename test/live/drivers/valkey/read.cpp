// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <chrono>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

// ers
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/time.hpp>
#include <erslib/core/type/uuid.hpp>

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


FLUXMT_TEST_CASE("valkey live: every value written by SET reads back", "[valkey]") {
    Sandbox sb;
    const auto key = sb.key("value");

    namespace chr = std::chrono;

    const auto day = ers::date_t(chr::year { 2026 } / 11 / 24);
    const ers::timestamp_t stamp = day + chr::hours { 12 } + chr::minutes { 30 } + chr::seconds { 5 } + chr::microseconds { 123456 };
    const auto uid = ers::to_uuid("123e4567-e89b-12d3-a456-426614174000");
    const flux::value_bytes_t blob { std::byte { 1 }, std::byte { 0 }, std::byte { 255 } };

    const auto stored = [&](flux::Value value) {
        sb.run({ "SET", key, std::move(value) });
        return sb.run({ "GET", key });
    };

    CHECK(vk::read_scalar<bool>(stored(true)));
    CHECK_FALSE(vk::read_scalar<bool>(stored(false)));
    CHECK(vk::read_scalar<ers::i64>(stored(ers::i64 { -7 })) == -7);
    CHECK(vk::read_scalar<ers::u64>(stored(std::numeric_limits<ers::u64>::max())) == std::numeric_limits<ers::u64>::max());
    CHECK(vk::read_scalar<double>(stored(2.5)) == 2.5);
    CHECK(vk::read_scalar<std::string>(stored("café ✓"s)) == "café ✓");
    CHECK(vk::read_scalar<flux::value_bytes_t>(stored(blob)) == blob);
    CHECK(vk::read_scalar<ers::date_t>(stored(day)) == day);
    CHECK(vk::read_scalar<ers::timestamp_t>(stored(stamp)) == stamp);
    CHECK(vk::read_scalar<ers::uuid>(stored(uid)) == uid);
}

FLUXMT_TEST_CASE("valkey live: NULL, array and map arguments are refused", "[valkey]") {
    Sandbox sb;
    const auto key = sb.key("refused");

    CHECK_THROWS_AS(sb.run({ "SET", key, flux::Value {} }), std::invalid_argument);
    CHECK_THROWS_AS(sb.run({ "SET", key, flux::Value(flux::value_array_t { 1, 2 }) }), std::invalid_argument);
    CHECK_THROWS_AS(sb.run({ "SET", key, flux::Value(flux::value_map_t {}) }), std::invalid_argument);
}

FLUXMT_TEST_CASE("valkey live: a hash without a field of the struct is ColumnMissing", "[valkey]") {
    Sandbox sb;
    const auto hash = sb.key("partial");

    sb.run({ "HSET", hash, "a", 1 });

    const auto got = flux::with_query(sb.db(), vk::command("HGETALL", hash)).try_read<pair_t>();

    REQUIRE_FALSE(got);
    CHECK(got.error().code() == flux::EReadError::ColumnMissing);
    CHECK(got.error().to_string().contains("b"));
}

FLUXMT_TEST_CASE("valkey live: MGET with a missing key reads as maybe elements", "[valkey]") {
    Sandbox sb;

    sb.run({ "SET", sb.key("here"), "x" });

    const auto got = flux::with_query(sb.db(), vk::command("MGET", sb.key("here"), sb.key("gone")))
        .read<std::tuple<ers::maybe<std::string>, ers::maybe<std::string>>>();

    CHECK(std::get<0>(got) == ers::maybe<std::string>("x"s));
    CHECK_FALSE(std::get<1>(got));
}
