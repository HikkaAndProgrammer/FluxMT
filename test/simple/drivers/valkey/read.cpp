// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

// ers
#include <erslib/core/type/maybe.hpp>

// fluxmt
#include <fluxmt/drivers/valkey.hpp>

// test
#include "support/test_case.hpp"


using std::string_literals::operator ""s;


// Details ---------------------------------------------------------------------

namespace {
    namespace vk = flux::valkey;
    namespace chr = std::chrono;

    enum class Color { Red = 2 };

    flux::Value text(std::string what) {
        return flux::Value(std::move(what));
    }

    flux::Value integer(ers::i64 what) {
        return flux::Value(what);
    }

    flux::Value array(flux::value_array_t items) {
        return flux::Value(std::move(items));
    }

    template<typename Result>
    std::error_code code_of(const Result& result) {
        REQUIRE_FALSE(result);
        return result.error().code();
    }
}


// Scalars ---------------------------------------------------------------------

FLUXMT_TEST_CASE("valkey reads numbers from text and from integer replies", "[valkey]") {
    CHECK(vk::read_scalar<int>(text("42")) == 42);
    CHECK(vk::read_scalar<int>(text("-3")) == -3);
    CHECK(vk::read_scalar<int>(integer(7)) == 7);
    CHECK(vk::read_scalar<ers::u64>(text("18446744073709551615")) == 18446744073709551615ULL);
    CHECK(vk::read_scalar<std::uint8_t>(text("200")) == 200);
}

FLUXMT_TEST_CASE("valkey number errors keep their kind", "[valkey]") {
    CHECK(code_of(vk::try_read_scalar<int>(text("abc"))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(vk::try_read_scalar<int>(text(""))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(vk::try_read_scalar<int>(text("1.5"))) == flux::EReadError::TypeMismatch);
    CHECK(code_of(vk::try_read_scalar<std::uint8_t>(text("300"))) == flux::EReadError::OutOfRange);
    CHECK(code_of(vk::try_read_scalar<int>(text("99999999999999999999"))) == flux::EReadError::OutOfRange);
    CHECK(code_of(vk::try_read_scalar<ers::u64>(text("-1"))) == flux::EReadError::OutOfRange);
    CHECK(code_of(vk::try_read_scalar<int>(flux::Value())) == flux::EReadError::NullValue);
}

FLUXMT_TEST_CASE("valkey reads floats, including infinity and NaN", "[valkey]") {
    CHECK(vk::read_scalar<double>(text("2.5")) == 2.5);
    CHECK(vk::read_scalar<double>(text("-1e3")) == -1000.0);
    CHECK(vk::read_scalar<double>(integer(3)) == 3.0);
    CHECK(std::isinf(vk::read_scalar<double>(text("inf"))));
    CHECK(std::isnan(vk::read_scalar<double>(text("nan"))));
    CHECK(code_of(vk::try_read_scalar<double>(text("1.5.2"))) == flux::EReadError::TypeMismatch);
}

FLUXMT_TEST_CASE("valkey reads booleans and bytes written as text", "[valkey]") {
    CHECK(vk::read_scalar<bool>(text("1")));
    CHECK_FALSE(vk::read_scalar<bool>(text("0")));
    CHECK(vk::read_scalar<bool>(integer(1)));
    CHECK(code_of(vk::try_read_scalar<bool>(text("2"))) == flux::EReadError::TypeMismatch);

    CHECK(vk::read_scalar<flux::value_bytes_t>(text("ab")) == flux::value_bytes_t{ std::byte{ 'a' }, std::byte{ 'b' } });
}

FLUXMT_TEST_CASE("valkey reads text, enums, dates and timestamps", "[valkey]") {
    CHECK(vk::read_scalar<std::string>(text("hello")) == "hello");
    CHECK(vk::read_scalar<Color>(text("2")) == Color::Red);
    CHECK(vk::read_scalar<ers::date_t>(text("2020-02-03")) == ers::date_t(chr::year{ 2020 } / 2 / 3));
    CHECK(vk::read_scalar<ers::timestamp_t>(text("2020-02-03 04:05:06"))
        == ers::timestamp_t(ers::date_t(chr::year{ 2020 } / 2 / 3) + chr::hours{ 4 } + chr::minutes{ 5 } + chr::seconds{ 6 }));
}

FLUXMT_TEST_CASE("valkey nil is an empty maybe and nothing else", "[valkey]") {
    CHECK_FALSE(vk::read_scalar<ers::maybe<std::string>>(flux::Value()));
    CHECK_FALSE(vk::read_scalar<ers::maybe<int>>(flux::Value()));
    CHECK(vk::read_scalar<ers::maybe<int>>(text("5")) == ers::maybe<int>(5));

    CHECK(code_of(vk::try_read_scalar<std::string>(flux::Value())) == flux::EReadError::NullValue);
    CHECK(code_of(vk::try_read_scalar<ers::maybe<int>>(text("x"))) == flux::EReadError::TypeMismatch);
}

FLUXMT_TEST_CASE("valkey forms agree on success and failure", "[valkey]") {
    CHECK(vk::maybe_read_scalar<int>(text("5")) == ers::maybe<int>(5));
    CHECK_FALSE(vk::maybe_read_scalar<int>(text("x")));
    CHECK_THROWS(vk::read_scalar<int>(text("x")));
    CHECK(vk::try_read_scalar<int>(text("5")).value() == 5);
}


// Lists -----------------------------------------------------------------------

FLUXMT_TEST_CASE("valkey reads a list of numbers", "[valkey]") {
    CHECK(vk::read_list<int>(array({ text("1"), text("2"), integer(3) })) == std::vector<int>{ 1, 2, 3 });
    CHECK(vk::read_list<int>(array({})).empty());
    CHECK(vk::read_list<std::string>(array({ text("a"), text("b") })) == std::vector<std::string>{ "a", "b" });
}

FLUXMT_TEST_CASE("valkey list keeps nil elements as empty maybes", "[valkey]") {
    CHECK(vk::read_list<ers::maybe<int>>(array({ text("1"), flux::Value() }))
        == std::vector<ers::maybe<int>>{ 1, ers::none });
}

FLUXMT_TEST_CASE("valkey list error names the element", "[valkey]") {
    const auto read = vk::try_read_list<int>(array({ text("1"), text("x") }));

    CHECK(code_of(read) == flux::EReadError::TypeMismatch);
    CHECK(read.error().to_string().contains("element 1"));

    CHECK_FALSE(vk::maybe_read_list<int>(array({ text("1"), text("x") })));
    CHECK(code_of(vk::try_read_list<int>(text("1"))) == flux::EReadError::TypeMismatch);
}


// Tuples ----------------------------------------------------------------------

FLUXMT_TEST_CASE("valkey reads a tuple by position", "[valkey]") {
    CHECK(vk::read_tuple<std::string, int>(array({ text("a"), text("5") })) == std::tuple<std::string, int>{ "a", 5 });
}

FLUXMT_TEST_CASE("valkey tuple of the wrong size is a shape mismatch", "[valkey]") {
    CHECK(code_of(vk::try_read_tuple<int, int>(array({ text("1") }))) == flux::EReadError::ShapeMismatch);
    CHECK(code_of(vk::try_read_tuple<int>(array({ text("1"), text("2") }))) == flux::EReadError::ShapeMismatch);
    CHECK(code_of(vk::try_read_tuple<int>(integer(1))) == flux::EReadError::TypeMismatch);
}

FLUXMT_TEST_CASE("valkey tuple error names the element", "[valkey]") {
    const auto read = vk::try_read_tuple<int, int>(array({ text("1"), text("x") }));

    CHECK(code_of(read) == flux::EReadError::TypeMismatch);
    CHECK(read.error().to_string().contains("element 1"));
    CHECK_FALSE(vk::maybe_read_tuple<int, int>(array({ text("1"), text("x") })));
}

FLUXMT_TEST_CASE("valkey reads a scan reply as a nested shape", "[valkey]") {
    const auto reply = array({ text("17"), array({ text("k1"), text("k2") }) });
    const auto [cursor, keys] = vk::read_tuple<ers::u64, std::vector<std::string>>(reply);

    CHECK(cursor == 17);
    CHECK(keys == std::vector<std::string>{ "k1", "k2" });
}


// Hashes ----------------------------------------------------------------------

FLUXMT_TEST_CASE("valkey reads a flat reply as a hash", "[valkey]") {
    CHECK(vk::read_hash<int>(array({ text("a"), text("1"), text("b"), integer(2) }))
        == std::map<std::string, int>{ { "a", 1 }, { "b", 2 } });
    CHECK(vk::read_hash<std::string>(array({})).empty());
}

FLUXMT_TEST_CASE("valkey hash errors name the field", "[valkey]") {
    const auto read = vk::try_read_hash<int>(array({ text("a"), text("1"), text("b"), text("x") }));

    CHECK(code_of(read) == flux::EReadError::TypeMismatch);
    CHECK(read.error().to_string().contains("field 'b'"));

    CHECK(code_of(vk::try_read_hash<int>(array({ text("a") }))) == flux::EReadError::ShapeMismatch);
    CHECK_FALSE(vk::maybe_read_hash<int>(array({ text("a") })));
}
