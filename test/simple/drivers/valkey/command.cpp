// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

// fluxmt
#include <fluxmt/drivers/valkey.hpp>

// test
#include "support/test_case.hpp"


using std::string_literals::operator ""s;


// Details ---------------------------------------------------------------------

namespace {
    namespace vk = flux::impl::valkey;
    using argv_t = std::vector<flux::Value>;
}


// Commands --------------------------------------------------------------------

FLUXMT_TEST_CASE("valkey command numbers every argument", "[valkey]") {
    const auto statement = flux::valkey::command("SET", "user:1", 42);

    CHECK(statement.text == "$1 $2 $3");
    CHECK(statement.params == argv_t{ "SET"s, "user:1"s, ers::i64{ 42 } });
}

FLUXMT_TEST_CASE("valkey to_argv keeps a parameter as one argument", "[valkey]") {
    CHECK(vk::to_argv(flux::valkey::command("SET", "k", "two words")) == argv_t{ "SET"s, "k"s, "two words"s });
}

FLUXMT_TEST_CASE("valkey to_argv mixes words and parameters", "[valkey]") {
    const flux::statement_t statement { .text = "HSET $1 name $2", .params = { "user:1"s, "alice"s } };

    CHECK(vk::to_argv(statement) == argv_t{ "HSET"s, "user:1"s, "name"s, "alice"s });
}

FLUXMT_TEST_CASE("valkey to_argv refuses broken placeholders", "[valkey]") {
    CHECK_THROWS_AS(vk::to_argv({ .text = "GET $0", .params = { "k"s } }), std::invalid_argument);
    CHECK_THROWS_AS(vk::to_argv({ .text = "GET $2", .params = { "k"s } }), std::invalid_argument);
    CHECK_THROWS_AS(vk::to_argv({ .text = "GET $1x", .params = { "k"s } }), std::invalid_argument);
    CHECK_THROWS_AS(vk::to_argv({ .text = "   " }), std::invalid_argument);
}


// Arguments -------------------------------------------------------------------

FLUXMT_TEST_CASE("valkey arguments are sent as text", "[valkey]") {
    CHECK(vk::to_arg(true) == "1");
    CHECK(vk::to_arg(ers::i64{ -7 }) == "-7");
    CHECK(vk::to_arg(1.5) == "1.5");
    CHECK(vk::to_arg("hello"s) == "hello");
    CHECK(vk::to_arg(flux::value_bytes_t{ std::byte{ 'a' }, std::byte{ 0 } }) == std::string("a\0", 2));

    CHECK_THROWS_AS(vk::to_arg(flux::Value{}), std::invalid_argument);
    CHECK_THROWS_AS(vk::to_arg(flux::value_array_t{ 1, 2 }), std::invalid_argument);
    CHECK_THROWS_AS(vk::to_arg(flux::value_map_t{}), std::invalid_argument);
}
