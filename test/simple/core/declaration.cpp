// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <meta>
#include <string>
#include <string_view>
#include <type_traits>

// ers
#include <erslib/core/type/fixed_string.hpp>
#include <erslib/core/type/general.hpp>

// fluxmt
#include <fluxmt/reflect.hpp>

// test
#include "support/test_case.hpp"


// Details ---------------------------------------------------------------------

namespace shop {
    struct Schema : flux::reflect::Schema<"shop"> {
        flux::reflect::Extension<"pg_trgm"> pg_trgm;
    };

    struct Order {
        ers::u32 id;
        ers::u32 user_id;
        std::string status;

        [[=flux::reflect::Skip]]
        int cache = 0;
    };
}

template<>
struct flux::reflect::Declaration<shop::Order> : Table<"orders", shop::Schema> {
    Pk<"id"> orders_pk;
    Identity<"id"> id_identity;
    Fk<"user_id", "users", "id", EActionOnDelete::Cascade> orders_user_fk;
    Check<"status <> ''"> orders_status_check;
    Default<"status", ers::fixed_string("new")> status_default;
    Index<EIndexMethod::Gin, "status gin_trgm_ops"> orders_status_trgm;
};


// Compile-time checks ---------------------------------------------------------

static_assert(std::is_same_v<flux::reflect::Declaration<shop::Order>, flux::impl::Declaration<shop::Order>>);

static_assert(std::is_same_v<flux::reflect::Schema<"a">, flux::impl::Schema<"a">>);
static_assert(std::is_same_v<flux::reflect::NoSchema, flux::impl::NoSchema>);
static_assert(std::is_same_v<flux::reflect::Table<"a">, flux::impl::Table<"a">>);
static_assert(std::is_same_v<flux::reflect::Extension<"a">, flux::impl::Extension<"a">>);

static_assert(std::is_same_v<flux::reflect::Pk<"a", "b">, flux::impl::Pk<"a", "b">>);
static_assert(std::is_same_v<flux::reflect::Unique<"a">, flux::impl::Unique<"a">>);
static_assert(std::is_same_v<flux::reflect::Fk<"a", "b", "c">, flux::impl::Fk<"a", "b", "c">>);
static_assert(std::is_same_v<flux::reflect::Check<"a > 0">, flux::impl::Check<"a > 0">>);
static_assert(std::is_same_v<flux::reflect::EActionOnDelete, flux::impl::EActionOnDelete>);

static_assert(std::is_same_v<flux::reflect::Default<"a", 0>, flux::impl::Default<"a", 0>>);
static_assert(std::is_same_v<flux::reflect::Identity<"a">, flux::impl::Identity<"a">>);

static_assert(std::is_same_v<
    flux::reflect::Index<flux::reflect::EIndexMethod::Gin, "a">,
    flux::impl::Index<flux::impl::EIndexMethod::Gin, "a">
>);

static_assert(std::is_same_v<decltype(flux::reflect::raw_sql<"now()">), decltype(flux::impl::raw_sql<"now()">)>);
static_assert(std::is_same_v<decltype(flux::reflect::Column<"a", "b">), decltype(flux::Column<"a", "b">)>);
static_assert(std::is_same_v<decltype(flux::reflect::Skip), decltype(flux::Skip)>);

static_assert(std::is_base_of_v<flux::reflect::Table<"orders", shop::Schema>, flux::reflect::Declaration<shop::Order>>);
static_assert(std::is_same_v<flux::reflect::Declaration<shop::Order>::schema, shop::Schema>);
static_assert(flux::reflect::Declaration<shop::Order>::name == "orders");
static_assert(shop::Schema::name == "shop");

constexpr auto declared = std::define_static_array(
    std::meta::nonstatic_data_members_of(
        ^^flux::reflect::Declaration<shop::Order>,
        std::meta::access_context::current()
    )
);

static_assert(declared.size() == 6);
static_assert(std::meta::identifier_of(declared[0]) == "orders_pk");
static_assert(std::meta::identifier_of(declared[5]) == "orders_status_trgm");

static_assert(flux::impl::column_count<shop::Order> == 3);
static_assert(!flux::impl::has_column<shop::Order>("cache"));


// Tests -----------------------------------------------------------------------

FLUXMT_TEST_CASE("reflect: a declaration written with flux::reflect names", "[core]") {
    CHECK(flux::reflect::Declaration<shop::Order>::name == "orders");
    CHECK(flux::reflect::Declaration<shop::Order>::schema::name == "shop");
    CHECK(flux::impl::column_count<shop::Order> == 3);
}
