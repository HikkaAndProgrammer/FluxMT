// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <cstdint>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

// ers
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/drivers/valkey.hpp>

// test
#include "support/test_case.hpp"


// Details ---------------------------------------------------------------------

namespace {
    namespace vk = flux::valkey;

    using result_type = flux::QueryResult<vk::reply_t>;

    struct user_t {
        std::string name;
        int age;
    };

    struct [[=flux::AllowExtra]] name_only_t {
        std::string name;
    };

    flux::Value text(std::string what) {
        return flux::Value(std::move(what));
    }

    flux::Value integer(ers::i64 what) {
        return flux::Value(what);
    }

    flux::Value array(flux::value_array_t items) {
        return flux::Value(std::move(items));
    }

    result_type reply(flux::Value value, std::string_view command) {
        return result_type(vk::make_reply(std::move(value), command));
    }

    template<typename T>
    std::error_code code_of(const ers::Result<T>& result) {
        REQUIRE_FALSE(result);
        return result.error().code();
    }
}


// Scalars ---------------------------------------------------------------------

FLUXMT_TEST_CASE("valkey scalar reply is one cell, text reads into numbers", "[valkey]") {
    CHECK(reply(text("42"), "GET").read<int>() == 42);
    CHECK(reply(integer(7), "INCR").read<int>() == 7);
    CHECK(reply(text("hello"), "GET").read<std::string>() == "hello");
    CHECK(reply(text("1"), "EXISTS").read<bool>());
    CHECK(reply(text("2.5"), "GET").read<double>() == 2.5);
}

FLUXMT_TEST_CASE("valkey nil reply is no row", "[valkey]") {
    const auto missing = reply(flux::Value(), "GET");

    CHECK(missing.empty());
    CHECK_FALSE(missing.read<ers::maybe<std::string>>());
    CHECK(code_of(missing.try_read<std::string>()) == flux::EReadError::NoRows);
}

FLUXMT_TEST_CASE("valkey reply number errors keep their kind", "[valkey]") {
    CHECK(code_of(reply(text("abc"), "GET").try_read<int>()) == flux::EReadError::TypeMismatch);
    CHECK(code_of(reply(text("300"), "GET").try_read<std::uint8_t>()) == flux::EReadError::OutOfRange);
}


// Columns ---------------------------------------------------------------------

FLUXMT_TEST_CASE("valkey array reply is a column", "[valkey]") {
    const auto list = reply(array({ text("1"), text("2"), integer(3) }), "LRANGE");

    CHECK(list.row_count() == 3);
    CHECK(list.read<std::vector<int>>() == std::vector<int> { 1, 2, 3 });
    CHECK(reply(array({}), "LRANGE").read<std::vector<int>>().empty());

    CHECK(reply(array({ text("a"), text("b") }), "SMEMBERS").read<std::vector<std::string>>()
        == std::vector<std::string> { "a", "b" });
}

FLUXMT_TEST_CASE("valkey column keeps nil elements as empty maybes", "[valkey]") {
    CHECK(reply(array({ text("1"), flux::Value() }), "LRANGE").read<std::vector<ers::maybe<int>>>()
        == std::vector<ers::maybe<int>> { 1, ers::none });
}

FLUXMT_TEST_CASE("valkey column error names the row", "[valkey]") {
    const auto read = reply(array({ text("1"), text("x") }), "LRANGE").try_read<std::vector<int>>();

    CHECK(code_of(read) == flux::EReadError::TypeMismatch);
    CHECK(read.error().to_string().contains("row 1"));
}


// Rows ------------------------------------------------------------------------

FLUXMT_TEST_CASE("valkey MGET reply is one row read by position", "[valkey]") {
    const auto item = reply(array({ text("a"), flux::Value(), text("5") }), "MGET")
        .read<std::tuple<std::string, ers::maybe<std::string>, int>>();

    CHECK(item == std::tuple<std::string, ers::maybe<std::string>, int> { "a", ers::none, 5 });
}

FLUXMT_TEST_CASE("valkey SCAN reply is a cursor and its keys", "[valkey]") {
    const auto [cursor, keys] = reply(array({ text("17"), array({ text("k1"), text("k2") }) }), "SCAN")
        .read<std::tuple<ers::u64, std::vector<std::string>>>();

    CHECK(cursor == 17);
    CHECK(keys == std::vector<std::string> { "k1", "k2" });
}

FLUXMT_TEST_CASE("valkey row of the wrong size is a shape mismatch", "[valkey]") {
    const auto mget = reply(array({ text("1"), text("2") }), "MGET");

    CHECK(code_of(mget.try_read<std::tuple<int, int, int>>()) == flux::EReadError::ShapeMismatch);
}


// Hashes ----------------------------------------------------------------------

FLUXMT_TEST_CASE("valkey HGETALL reply reads into a struct by field name", "[valkey]") {
    const auto hash = reply(array({ text("name"), text("ann"), text("age"), text("31") }), "HGETALL");
    const auto user = hash.read<user_t>();

    CHECK(user.name == "ann");
    CHECK(user.age == 31);
}

FLUXMT_TEST_CASE("valkey hash is as strict as any row", "[valkey]") {
    const auto extra = reply(array({ text("name"), text("ann"), text("age"), text("31"), text("city"), text("x") }),
        "HGETALL");

    CHECK(code_of(extra.try_read<user_t>()) == flux::EReadError::ShapeMismatch);
    CHECK(extra.read<name_only_t>().name == "ann");

    const auto missing = reply(array({ text("name"), text("ann") }), "HGETALL");

    CHECK(code_of(missing.try_read<user_t>()) == flux::EReadError::ColumnMissing);
}

FLUXMT_TEST_CASE("valkey HGETALL of a missing key is no row", "[valkey]") {
    const auto none = reply(array({}), "HGETALL");

    CHECK(none.empty());
    CHECK_FALSE(none.read<ers::maybe<user_t>>());
    CHECK(code_of(none.try_read<user_t>()) == flux::EReadError::NoRows);
    CHECK(none.read<std::vector<user_t>>().empty());
    CHECK(none.view<user_t>().size() == 0);
}


// Shapes ----------------------------------------------------------------------

FLUXMT_TEST_CASE("valkey with_shape overrides the guess for an unknown command", "[valkey]") {
    const auto pairs = array({ text("name"), text("ann"), text("age"), text("31") });

    CHECK(reply(pairs, "FCALL").row_count() == 4);

    const auto hash = vk::with_shape(reply(pairs, "FCALL"), vk::EReplyShape::Hash);

    CHECK(hash.read<user_t>().age == 31);
}

FLUXMT_TEST_CASE("valkey command names are case blind", "[valkey]") {
    CHECK(reply(array({ text("name"), text("ann") }), "hgetall").read<name_only_t>().name == "ann");
}

FLUXMT_TEST_CASE("valkey odd or non-string hash falls back to a row", "[valkey]") {
    CHECK(vk::make_reply(array({ text("a"), text("b"), text("c") }), vk::EReplyShape::Hash).shape
        == vk::EReplyShape::Row);
    CHECK(vk::make_reply(array({ integer(1), text("b") }), vk::EReplyShape::Hash).shape
        == vk::EReplyShape::Row);
    CHECK(vk::make_reply(text("x"), vk::EReplyShape::Hash).shape == vk::EReplyShape::Scalar);
}
