// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <meta>
#include <string>
#include <string_view>
#include <type_traits>

// ers
#include <erslib/core/enum.hpp>
#include <erslib/core/type/fixed_string.hpp>

// fluxmt
#include <fluxmt/reflect/declaration.hpp>
#include <fluxmt/reflect/entries.hpp>

// test
#include "support/test_case.hpp"


namespace impl = flux::impl;


// Details ---------------------------------------------------------------------

namespace {
    struct shop_t : impl::Schema<"shop"> {
        impl::Extension<"pg_trgm"> pg_trgm;
    };

    struct order_t {
        unsigned id;
        unsigned user_id;
        std::string status;
    };

    struct plain_t {
        int id;
    };
}

template<>
struct flux::impl::Declaration<order_t> : Table<"orders", shop_t> {
    Pk<"id"> orders_pk;
    Identity<"id"> id_identity;
    Unique<"user_id", "status"> orders_user_status_key;
    Fk<"user_id", "users", "id", EActionOnDelete::Cascade> orders_user_fk;
    Check<"status <> ''"> orders_status_check;
    Default<"status", ers::fixed_string("new")> status_default;
    Index<EIndexMethod::Gin, "status gin_trgm_ops", "status <> ''"> orders_status_trgm;
};


// Compile-time checks ---------------------------------------------------------

static_assert(impl::IsSchemaType<shop_t>);
static_assert(impl::IsSchemaType<impl::NoSchema>);
static_assert(!impl::IsSchemaType<plain_t>);
static_assert(shop_t::name == "shop");
static_assert(impl::NoSchema::name.empty());

static_assert(impl::IsEntryOf<impl::Table<"t">, impl::EType::Table>);
static_assert(impl::IsEntryOf<impl::Extension<"x">, impl::EType::Extension>);
static_assert(impl::IsEntryOf<impl::Pk<"id">, impl::EType::Pk>);
static_assert(impl::IsEntryOf<impl::Unique<"id">, impl::EType::Unique>);
static_assert(impl::IsEntryOf<impl::Fk<"a", "b", "c">, impl::EType::Fk>);
static_assert(impl::IsEntryOf<impl::Check<"a > 0">, impl::EType::Check>);
static_assert(impl::IsEntryOf<impl::Default<"a", 0>, impl::EType::Default>);
static_assert(impl::IsEntryOf<impl::Identity<"a">, impl::EType::Identity>);
static_assert(impl::IsEntryOf<impl::Index<impl::EIndexMethod::Hash, "a">, impl::EType::Index>);
static_assert(!impl::IsEntryOf<impl::Pk<"id">, impl::EType::Unique>);
static_assert(!impl::IsEntryOf<int, impl::EType::Pk>);

static_assert(impl::Table<"t">::name == "t");
static_assert(std::is_same_v<impl::Table<"t">::schema, impl::NoSchema>);
static_assert(impl::Table<"t", shop_t>::schema::name == "shop");
static_assert(impl::Extension<"pg_trgm">::name == "pg_trgm");

static_assert(impl::Pk<"a", "b">::columns.size() == 2);
static_assert(impl::Pk<"a", "b">::columns[1] == "b");
static_assert(impl::Unique<"a">::columns[0] == "a");

using fk_t = impl::Fk<"user_id", "users", "id", impl::EActionOnDelete::SetNull>;
static_assert(fk_t::column == "user_id");
static_assert(fk_t::table == "users");
static_assert(fk_t::ref_column == "id");
static_assert(fk_t::on_delete == impl::EActionOnDelete::SetNull);
static_assert(impl::Fk<"a", "b", "c">::on_delete == impl::EActionOnDelete::None);

static_assert(impl::Check<"a > 0">::expression == "a > 0");

static_assert(impl::Default<"n", 0>::value == 0);
static_assert(impl::Default<"f", true>::value);
static_assert(impl::Default<"s", ers::fixed_string("x")>::value.to_sv() == "x");
static_assert(impl::Default<"s", ers::fixed_string("x")>::field == "s");
static_assert(impl::IsRawSql<std::remove_cvref_t<decltype(impl::Default<"t", impl::raw_sql<"now()">>::value)>>);
static_assert(std::remove_cvref_t<decltype(impl::Default<"t", impl::raw_sql<"now()">>::value)>::sql == "now()");
static_assert(!impl::IsRawSql<int>);

static_assert(impl::Identity<"id">::field == "id");

using index_t = impl::Index<impl::EIndexMethod::Gin, "title gin_trgm_ops", "title <> ''">;
static_assert(index_t::method == impl::EIndexMethod::Gin);
static_assert(index_t::expression == "title gin_trgm_ops");
static_assert(index_t::where == "title <> ''");
static_assert(impl::Index<impl::EIndexMethod::BTree, "id">::where.empty());

static_assert(impl::entry_columns<impl::Pk<"a", "b">>.size() == 2);
static_assert(impl::entry_columns<fk_t>.size() == 1);
static_assert(impl::entry_columns<fk_t>[0] == "user_id");
static_assert(impl::entry_columns<impl::Default<"a", 0>>[0] == "a");
static_assert(impl::entry_columns<impl::Check<"a > 0">>.empty());
static_assert(impl::entry_columns<index_t>.empty());
static_assert(impl::entry_references<fk_t>.size() == 1);
static_assert(impl::entry_references<fk_t>[0] == "users");
static_assert(impl::entry_references<impl::Pk<"id">>.empty());

static_assert(std::is_base_of_v<impl::Table<"orders", shop_t>, impl::Declaration<order_t>>);

constexpr auto declared = std::define_static_array(
    std::meta::nonstatic_data_members_of(^^impl::Declaration<order_t>, std::meta::access_context::current())
);

static_assert(declared.size() == 7);
static_assert(std::meta::identifier_of(declared[0]) == "orders_pk");
static_assert(std::meta::identifier_of(declared[3]) == "orders_user_fk");
static_assert(std::meta::identifier_of(declared[6]) == "orders_status_trgm");


// Tests -----------------------------------------------------------------------

FLUXMT_TEST_CASE("entries: index method is spelled in lower case", "[core]") {
    CHECK(ers::enum_utils::to_string(impl::EIndexMethod::BTree) == "btree");
    CHECK(ers::enum_utils::to_string(impl::EIndexMethod::Gin) == "gin");
    CHECK(ers::enum_utils::to_string(impl::EIndexMethod::Brin) == "brin");
}

FLUXMT_TEST_CASE("entries: a declaration is a table plus its entries", "[core]") {
    CHECK(impl::Declaration<order_t>::name == "orders");
    CHECK(impl::Declaration<order_t>::schema::name == "shop");
    CHECK(impl::entry_references<impl::Fk<"user_id", "users", "id">>[0] == "users");
}
