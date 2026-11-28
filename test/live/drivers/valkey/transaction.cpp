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


FLUXMT_TEST_CASE("valkey live: queued commands run together on commit", "[valkey]") {
    Sandbox sb;
    const auto key = sb.key("counter");

    flux::with_tx(sb.db(), [&](vk::transaction& tx) {
        tx.queue({ "SET", key, 1 });
        tx.queue({ "INCR", key });
        vk::queue(tx, vk::command("INCRBY", key, 10));
        }, "multi");

    CHECK(sb.run({ "GET", key }) == "12"s);
}

FLUXMT_TEST_CASE("valkey live: commit hands out the answers in order", "[valkey]") {
    Sandbox sb;
    const auto key = sb.key("counter");

    auto lease = sb.db().acquire_or_throw();
    vk::transaction tx(*lease, "answers");

    tx.queue({ "SET", key, 1 });
    tx.queue({ "INCR", key });
    tx.queue({ "GET", key });
    tx.commit();

    CHECK(tx.results() == flux::value_array_t{ "OK"s, ers::i64{ 2 }, "2"s });
}

FLUXMT_TEST_CASE("valkey live: an exception discards the queued commands", "[valkey]") {
    Sandbox sb;
    const auto key = sb.key("value");

    REQUIRE_THROWS_AS(flux::with_tx(sb.db(), [&](vk::transaction& tx) {
        tx.queue({ "SET", key, "v" });
        throw std::runtime_error("changed my mind");
        }, "discard"), std::runtime_error);

    CHECK(sb.run({ "EXISTS", key }) == ers::i64{ 0 });
}

FLUXMT_TEST_CASE("valkey live: a transaction refuses misuse", "[valkey]") {
    Sandbox sb;
    auto lease = sb.db().acquire_or_throw();
    vk::transaction tx(*lease, "misuse");

    tx.queue({ "SET", sb.key("a"), 1 });

    CHECK_THROWS_AS(tx.exec({ "GET", sb.key("a") }), std::logic_error);
    CHECK_THROWS_AS(tx.watch(sb.key("a")), std::logic_error);
}

FLUXMT_TEST_CASE("valkey live: a watched key changed by someone else fails the commit", "[valkey]") {
    Sandbox sb({ .min_size = 1, .max_size = 2 });
    const auto key = sb.key("balance");
    sb.run({ "SET", key, 100 });

    const auto result = flux::try_with_tx(sb.db(), [&](vk::transaction& tx) {
        tx.watch(key);
        sb.run({ "SET", key, 0 });
        tx.queue({ "DECRBY", key, 30 });
        }, "conflict");

    REQUIRE(!result);
    CHECK(result.error().code() == flux::EDbError::SerializationFailure);
    CHECK(sb.run({ "GET", key }) == "0"s);
}

FLUXMT_TEST_CASE("valkey live: with_tx retries after a watch conflict", "[valkey]") {
    Sandbox sb({ .min_size = 1, .max_size = 2 });
    const auto key = sb.key("balance");
    sb.run({ "SET", key, 100 });

    int attempts = 0;

    flux::with_tx(sb.db(), [&](vk::transaction& tx) {
        tx.watch(key);
        const auto balance = tx.exec({ "GET", key });

        if (++attempts == 1)
            sb.run({ "SET", key, 50 });

        tx.queue({ "SET", key, std::stoll(*balance.get_if<std::string>()) - 30 });
        }, flux::tx_options_t{
            .label = "retry",
            .retries = 1
        });

    CHECK(attempts == 2);
    CHECK(sb.run({ "GET", key }) == "20"s);
}
