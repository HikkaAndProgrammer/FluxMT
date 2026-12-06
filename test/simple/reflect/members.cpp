// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <cstddef>

// fluxmt
#include <fluxmt/reflect/members.hpp>

// test
#include "support/test_case.hpp"


// Details ---------------------------------------------------------------------

namespace {
    struct base_t {
        int a;
    };

    struct sample_t : base_t {
        int plain;

        [[=flux::Column<"renamed">]]
        int named;

        [[=flux::Column<"", "VARCHAR(120)">]]
        int typed;

        [[=flux::Column<"both", "TEXT">]]
        int full;

        [[=flux::Skip]]
        int cache;
    };

    constexpr auto list = flux::impl::column_list<sample_t>;
}


// Compile-time checks ---------------------------------------------------------

static_assert(flux::impl::column_count<sample_t> == 5);

static_assert(flux::impl::column_name<list[0]> == "a");
static_assert(flux::impl::column_name<list[1]> == "plain");
static_assert(flux::impl::column_name<list[2]> == "renamed");
static_assert(flux::impl::column_name<list[3]> == "typed");
static_assert(flux::impl::column_name<list[4]> == "both");

static_assert(flux::impl::column_type_name<list[0]>.empty());
static_assert(flux::impl::column_type_name<list[1]>.empty());
static_assert(flux::impl::column_type_name<list[2]>.empty());
static_assert(flux::impl::column_type_name<list[3]> == "VARCHAR(120)");
static_assert(flux::impl::column_type_name<list[4]> == "TEXT");

static_assert(flux::impl::has_column<sample_t>("a"));
static_assert(flux::impl::has_column<sample_t>("renamed"));
static_assert(!flux::impl::has_column<sample_t>("named"));
static_assert(!flux::impl::has_column<sample_t>("cache"));


// Tests -----------------------------------------------------------------------

FLUXMT_TEST_CASE("members: column names and types", "[core]") {
    CHECK(flux::impl::column_name<list[2]> == "renamed");
    CHECK(flux::impl::column_type_name<list[3]> == "VARCHAR(120)");
}

FLUXMT_TEST_CASE("members: Skip leaves a field out", "[core]") {
    CHECK(flux::impl::column_count<sample_t> == 5);
    CHECK_FALSE(flux::impl::has_column<sample_t>("cache"));
}
