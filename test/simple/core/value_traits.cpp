// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// fluxmt
#include <fluxmt/core.hpp>

// test
#include "support/test_case.hpp"


namespace {
    enum class Color { Red = 2 };

    struct Money {
        int cents;
    };
}

template<>
struct flux::ext::value_traits<Money> : value_encoder<Money, value_traits<Money>> {
    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(const Money& what, OnError&&) {
        return Value(custom_value_t {
            .type = "money",
            .text = std::to_string(what.cents)
        });
    }
};


FLUXMT_TEST_CASE("value traits numbers", "[core]") {
    REQUIRE(flux::encode(5) == flux::Value(ers::i64{ 5 }));
    REQUIRE(flux::encode(short{ 3 }) == flux::Value(ers::i64{ 3 }));
    REQUIRE(flux::encode(5u) == flux::Value(ers::u64{ 5 }));
    REQUIRE(flux::encode(ers::u64{ 7 }) == flux::Value(ers::u64{ 7 }));
    REQUIRE(flux::encode(1.5f) == flux::Value(ers::f64{ 1.5 }));
    REQUIRE(flux::encode(true) == flux::Value(true));
    REQUIRE(flux::encode(Color::Red) == flux::Value(ers::i64{ 2 }));
}

FLUXMT_TEST_CASE("value traits text and bytes", "[core]") {
    const std::string expected = "text";

    REQUIRE(flux::encode("text") == flux::Value(expected));
    REQUIRE(flux::encode(std::string_view("text")) == flux::Value(expected));
    REQUIRE(flux::encode(std::string("text")) == flux::Value(expected));

    const flux::value_bytes_t blob{ std::byte{ 1 }, std::byte{ 0 } };
    REQUIRE(flux::encode(blob) == flux::Value(blob));
}

FLUXMT_TEST_CASE("value traits arrays and optionals", "[core]") {
    REQUIRE(flux::encode(std::vector<int>{ 1, 2 })
        == flux::Value(flux::value_array_t{ ers::i64{ 1 }, ers::i64{ 2 } }));
    REQUIRE(flux::encode(std::vector<int>{}) == flux::Value(flux::value_array_t{}));

    const auto nested = flux::encode(std::vector<std::vector<int>>{ { 1 }, {} });
    REQUIRE(nested.get_if<flux::value_array_t>()->size() == 2);

    REQUIRE(flux::encode(std::optional<int>{}).is_null());
    REQUIRE(flux::encode(std::optional<int>{ 7 }) == flux::Value(ers::i64{ 7 }));
}

FLUXMT_TEST_CASE("value traits are extensible", "[core]") {
    REQUIRE(flux::encode(Money{ 250 }) == flux::Value(flux::custom_value_t { "money", "250" }));
    REQUIRE(flux::encode(flux::Value(ers::i64{ 9 })) == flux::Value(ers::i64{ 9 }));
}
