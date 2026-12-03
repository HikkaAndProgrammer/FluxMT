// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <string>
#include <utility>

// fluxmt
#include <fluxmt/core.hpp>
#include <fluxmt/core/read/failure.hpp>

// test
#include "support/test_case.hpp"


FLUXMT_TEST_CASE("value alternatives", "[core]") {
    REQUIRE(flux::Value{}.is_null());
    REQUIRE(*flux::Value{ true }.get_if<bool>());
    REQUIRE(*flux::Value{ ers::i64{ 7 } }.get_if<ers::i64>() == 7);
    REQUIRE(*flux::Value{ std::string("x") }.get_if<std::string>() == "x");
    REQUIRE(flux::Value{ 7 }.get_if<ers::i64>() != nullptr);
    REQUIRE(flux::Value{ "text" }.get_if<std::string>() != nullptr);
}

FLUXMT_TEST_CASE("value equality", "[core]") {
    REQUIRE(flux::Value{ 1 } == flux::Value{ 1 });
    REQUIRE(flux::Value{ 1 } != flux::Value{ 2 });
    REQUIRE(flux::Value{} == flux::Value{});
    REQUIRE(flux::Value{ flux::value_array_t{ 1, 2 } } == flux::Value{ flux::value_array_t{ 1, 2 } });
}

FLUXMT_TEST_CASE("value holds a string map", "[core]") {
    flux::value_map_t map;
    map.emplace("a", flux::Value { 1 });
    map.emplace("b", flux::Value { flux::value_array_t { 1, 2 } });

    const flux::Value value { map };
    const auto* held = value.get_if<flux::value_map_t>();

    REQUIRE(held);
    CHECK(held->size() == 2);
    CHECK(*held->at("a").get_if<ers::i64>() == 1);
    CHECK(flux::impl::type_name(value) == "map");
}

FLUXMT_TEST_CASE("value map copies deeply and compares by content", "[core]") {
    flux::value_map_t map;
    map.emplace("a", flux::Value { 1 });

    const flux::Value first { map };
    flux::Value second = first;

    CHECK(first == second);

    flux::value_map_t changed = *second.get_if<flux::value_map_t>();
    changed.insert_or_assign("a", flux::Value { 2 });

    CHECK(flux::Value { changed } != first);
    CHECK(*first.get_if<flux::value_map_t>()->at("a").get_if<ers::i64>() == 1);

    flux::Value moved = std::move(second);
    CHECK(moved == first);
}

FLUXMT_TEST_CASE("value map nests in itself", "[core]") {
    flux::value_map_t inner;
    inner.emplace("x", flux::Value { 1 });

    flux::value_map_t outer;
    outer.emplace("inner", flux::Value { inner });

    const flux::Value value { outer };
    const auto& found = value.get_if<flux::value_map_t>()->at("inner");

    REQUIRE(found.get_if<flux::value_map_t>());
    CHECK(*found.get_if<flux::value_map_t>()->at("x").get_if<ers::i64>() == 1);
}
