// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <meta>
#include <string>
#include <type_traits>

// ers
#include <erslib/core/type/general.hpp>

// fluxmt
#include <fluxmt/reflect.hpp>

// test
#include "support/test_case.hpp"


// Details ---------------------------------------------------------------------

namespace schema_test::shop {
    struct Schema : flux::reflect::Schema<"shop"> {
        flux::reflect::Extension<"pg_trgm"> pg_trgm;
        flux::reflect::Extension<"unaccent"> unaccent;
    };

    struct OrderItem {
        ers::u32 order_id;
        ers::u32 product_id;
        ers::u32 position;
    };

    struct Order {
        ers::u32 id;
        ers::u32 user_id;
        std::string status;

        [[=flux::Skip]]
        int cache = 0;
    };

    struct User {
        ers::u32 id;
        std::string email;
    };

    struct Product {
        ers::u32 id;
        std::string title;
    };

    namespace audit {
        struct Entry {
            ers::u32 id;
            ers::u32 user_id;
        };
    }
}

namespace schema_test::keys {
    struct Schema : flux::reflect::Schema<"keys"> {};

    struct Plain {
        ers::u32 id;
        std::string name;
    };

    struct Pair {
        ers::u32 a;
        ers::u32 b;
    };

    struct Word {
        std::string code;
    };

    struct Forced {
        std::string code;
        ers::u32 n;
    };

    struct Renamed {
        [[=flux::Column<"id">]]
        ers::u32 key;

        std::string name;
    };
}

namespace schema_test::loose {
    struct Thing {
        int id;
    };

    struct Broken {
        int id;
    };

    struct NotTable {
        int id;
    };
}

namespace schema_test::dangling {
    struct Schema : flux::reflect::Schema<"dangling"> {};

    struct Order {
        int id;
    };
}

namespace schema_test::cycle {
    struct Schema : flux::reflect::Schema<"cycle"> {};

    struct Alpha {
        int id;
    };

    struct Beta {
        int id;
    };
}

namespace schema_test::twice {
    struct Schema : flux::reflect::Schema<"twice"> {};

    struct First {
        int id;
    };

    struct Second {
        int id;
    };
}

namespace schema_test::empty {
    struct Schema : flux::reflect::Schema<"empty"> {};

    struct Plain {
        int id;
    };
}


template<>
struct flux::reflect::Declaration<schema_test::shop::OrderItem> : Table<"order_items", schema_test::shop::Schema> {
    Pk<"order_id", "product_id"> order_items_pk;
    Fk<"order_id", "orders", "id", EActionOnDelete::Cascade> order_items_order_fk;
    Fk<"product_id", "products", "id"> order_items_product_fk;
};

template<>
struct flux::reflect::Declaration<schema_test::shop::Order> : Table<"orders", schema_test::shop::Schema> {
    Pk<"id"> orders_pk;
    Fk<"user_id", "users", "id"> orders_user_fk;
};

template<>
struct flux::reflect::Declaration<schema_test::shop::User> : Table<"users", schema_test::shop::Schema> {
    Pk<"id"> users_pk;
    Unique<"email"> users_email_key;
};

template<>
struct flux::reflect::Declaration<schema_test::shop::Product> : Table<"products", schema_test::shop::Schema> {
    Pk<"id"> products_pk;
};

template<>
struct flux::reflect::Declaration<schema_test::shop::audit::Entry> : Table<"entries", schema_test::shop::Schema> {
    Pk<"id"> entries_pk;
    Fk<"user_id", "users", "id"> entries_user_fk;
};

template<>
struct flux::reflect::Declaration<schema_test::keys::Plain> : Table<"plains", schema_test::keys::Schema> {
    Pk<"id"> plain_pk;
};

template<>
struct flux::reflect::Declaration<schema_test::keys::Pair> : Table<"pairs", schema_test::keys::Schema> {
    Pk<"a", "b"> pair_pk;
};

template<>
struct flux::reflect::Declaration<schema_test::keys::Word> : Table<"words", schema_test::keys::Schema> {
    Pk<"code"> word_pk;
};

template<>
struct flux::reflect::Declaration<schema_test::keys::Forced> : Table<"forced", schema_test::keys::Schema> {
    Pk<"code"> forced_pk;
    Identity<"n"> n_identity;
};

template<>
struct flux::reflect::Declaration<schema_test::keys::Renamed> : Table<"renamed", schema_test::keys::Schema> {
    Pk<"id"> renamed_pk;
};

template<>
struct flux::reflect::Declaration<schema_test::loose::Thing> : Table<"things"> {
    Pk<"id"> things_pk;
};

template<>
struct flux::reflect::Declaration<schema_test::loose::Broken> : Table<"broken"> {
    Unique<"missing"> broken_key;
};

template<>
struct flux::reflect::Declaration<schema_test::dangling::Order> : Table<"orders", schema_test::dangling::Schema> {
    Fk<"id", "ghosts", "id"> order_ghost_fk;
};

template<>
struct flux::reflect::Declaration<schema_test::cycle::Alpha> : Table<"alpha", schema_test::cycle::Schema> {
    Fk<"id", "beta", "id"> alpha_beta_fk;
};

template<>
struct flux::reflect::Declaration<schema_test::cycle::Beta> : Table<"beta", schema_test::cycle::Schema> {
    Fk<"id", "alpha", "id"> beta_alpha_fk;
};

template<>
struct flux::reflect::Declaration<schema_test::twice::First> : Table<"same", schema_test::twice::Schema> {};

template<>
struct flux::reflect::Declaration<schema_test::twice::Second> : Table<"same", schema_test::twice::Schema> {};


namespace impl = flux::impl;

using shop_schema = schema_test::shop::Schema;

using schema_test::keys::Forced;
using schema_test::keys::Pair;
using schema_test::keys::Plain;
using schema_test::keys::Renamed;
using schema_test::keys::Word;


// Names -----------------------------------------------------------------------

static_assert(impl::table_name<schema_test::shop::Order> == "orders");
static_assert(std::is_same_v<impl::schema_of<schema_test::shop::Order>, shop_schema>);
static_assert(impl::schema_name<schema_test::shop::Order> == "shop");
static_assert(impl::qualified_name<schema_test::shop::Order> == "shop.orders");
static_assert(impl::qualified_name<schema_test::shop::audit::Entry> == "shop.entries");

static_assert(impl::table_name<schema_test::loose::Thing> == "things");
static_assert(impl::schema_name<schema_test::loose::Thing>.empty());
static_assert(impl::qualified_name<schema_test::loose::Thing> == "things");

static_assert(impl::IsEntity<schema_test::shop::Order>);
static_assert(impl::IsEntity<schema_test::loose::Thing>);
static_assert(!impl::IsEntity<schema_test::loose::NotTable>);
static_assert(!impl::IsEntity<int>);

static_assert(impl::declaration_list<schema_test::shop::Order>.size() == 2);
static_assert(impl::column_count<schema_test::shop::Order> == 3);

static_assert(impl::qualify("shop", "orders") == "shop.orders");
static_assert(impl::qualify("shop", "other.orders") == "other.orders");
static_assert(impl::qualify("", "orders") == "orders");


// Keys ------------------------------------------------------------------------

static_assert(impl::primary_key<Plain>.size() == 1);
static_assert(impl::primary_key<Plain>[0] == "id");
static_assert(impl::primary_key<Pair>.size() == 2);
static_assert(impl::primary_key<Pair>[1] == "b");
static_assert(impl::primary_key<schema_test::loose::Broken>.empty());

static_assert(impl::pk_constraint<Plain> == "plain_pk");
static_assert(impl::pk_constraint<Pair> == "pair_pk");
static_assert(impl::pk_constraint<schema_test::loose::Broken>.empty());

static_assert(impl::is_pk_column<Plain, impl::column_list<Plain>[0]>);
static_assert(!impl::is_pk_column<Plain, impl::column_list<Plain>[1]>);

static_assert(impl::pk_members<Pair>.size() == 2);
static_assert(std::meta::identifier_of(impl::pk_members<Pair>[0]) == "a");
static_assert(std::meta::identifier_of(impl::pk_members<Pair>[1]) == "b");
static_assert(impl::pk_members<Renamed>.size() == 1);
static_assert(std::meta::identifier_of(impl::pk_members<Renamed>[0]) == "key");

static_assert(impl::is_identity_column<Plain, impl::column_list<Plain>[0]>);
static_assert(!impl::is_identity_column<Plain, impl::column_list<Plain>[1]>);
static_assert(impl::identity_column<Plain> == "id");
static_assert(impl::has_identity<Plain>);
static_assert(impl::identity_column<Renamed> == "id");
static_assert(impl::identity_column<Forced> == "n");
static_assert(!impl::has_identity<Pair>);
static_assert(!impl::has_identity<Word>);


// Validation ------------------------------------------------------------------

static_assert(impl::is_declaration_valid<Plain>);
static_assert(impl::is_declaration_valid<schema_test::shop::Order>);
static_assert(impl::is_declaration_valid<schema_test::loose::Thing>);
static_assert(!impl::is_declaration_valid<schema_test::loose::Broken>);


// Collecting ------------------------------------------------------------------

static_assert(impl::plan_schema<shop_schema>().error.empty());
static_assert(impl::entities_of<shop_schema>.size() == 5);
static_assert(impl::entities_of<shop_schema>[0] == ^^schema_test::shop::User);
static_assert(impl::entities_of<shop_schema>[1] == ^^schema_test::shop::Order);
static_assert(impl::entities_of<shop_schema>[2] == ^^schema_test::shop::Product);
static_assert(impl::entities_of<shop_schema>[3] == ^^schema_test::shop::OrderItem);
static_assert(impl::entities_of<shop_schema>[4] == ^^schema_test::shop::audit::Entry);

static_assert(impl::extensions_of<shop_schema>.size() == 2);
static_assert(impl::extensions_of<shop_schema>[0] == "pg_trgm");
static_assert(impl::extensions_of<shop_schema>[1] == "unaccent");
static_assert(impl::extensions_of<schema_test::keys::Schema>.empty());

static_assert(impl::entities_of<schema_test::keys::Schema>.size() == 5);

static_assert(impl::plan_schema<schema_test::dangling::Schema>().error.contains("unknown table 'dangling.ghosts'"));
static_assert(impl::plan_schema<schema_test::cycle::Schema>().error.contains("cycle"));
static_assert(impl::plan_schema<schema_test::twice::Schema>().error.contains("more than one entity"));
static_assert(impl::plan_schema<schema_test::empty::Schema>().error.contains("no entities found"));
static_assert(impl::plan_schema<impl::NoSchema>().entities.empty());


// Tests -----------------------------------------------------------------------

FLUXMT_TEST_CASE("schema: tables come in foreign key order", "[core]") {
    CHECK(impl::entities_of<shop_schema>.size() == 5);
    CHECK(impl::qualified_name<schema_test::shop::OrderItem> == "shop.order_items");
}

FLUXMT_TEST_CASE("schema: keys and identity", "[core]") {
    CHECK(impl::identity_column<Plain> == "id");
    CHECK(impl::pk_constraint<Pair> == "pair_pk");
    CHECK_FALSE(impl::has_identity<Word>);
}
