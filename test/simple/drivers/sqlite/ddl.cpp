// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <string>
#include <string_view>

// ers
#include <erslib/contrib/json.hpp>
#include <erslib/core/type/fixed_string.hpp>
#include <erslib/core/type/general.hpp>
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/time.hpp>

// fluxmt
#include <fluxmt/core/numeric.hpp>
#include <fluxmt/core/scaled.hpp>
#include <fluxmt/drivers/sqlite/ddl.hpp>

// test
#include "support/test_case.hpp"


namespace lite = flux::impl::sqlite;


// Details ---------------------------------------------------------------------

namespace sqlite_ddl_test::shop {
    struct Schema : flux::reflect::Schema<"shop"> {};

    struct Order {
        ers::u32 id;
        ers::u32 user_id;
        std::string status;
        ers::maybe<std::string> note;
        bool paid;
        ers::i64 total;
        ers::timestamp_t created;

        [[=flux::Skip]]
        int cache = 0;
    };
}

namespace sqlite_ddl_test::loose {
    struct Image {
        ers::u32 id;
        std::string url;
        std::string path;
    };

    struct Item {
        ers::u32 shop_id;
        ers::u32 item_id;
        flux::impl::numeric_t price;
        flux::impl::decimal_t<2> total;
        flux::value_bytes_t blob;
        utl::Json meta;
        ers::f64 weight;
    };
}


template<>
struct flux::reflect::Declaration<sqlite_ddl_test::shop::Order> : Table<"orders", sqlite_ddl_test::shop::Schema> {
    Pk<"id"> orders_pk;
    Identity<"id"> id_identity;
    Fk<"user_id", "users", "id", EActionOnDelete::Cascade> orders_user_fk;
    Check<"total >= 0"> orders_total_check;
    Default<"status", ers::fixed_string("new")> status_default;
    Default<"paid", false> paid_default;
    Default<"total", 0> total_default;
    Default<"created", raw_sql<"CURRENT_TIMESTAMP">> created_default;
    Index<EIndexMethod::BTree, "status", "status <> ''"> orders_status_idx;
};

template<>
struct flux::reflect::Declaration<sqlite_ddl_test::loose::Image> : Table<"images"> {
    Pk<"id"> images_pk;
    Unique<"url"> images_url_key;
    Unique<"path"> images_path_key;
};

template<>
struct flux::reflect::Declaration<sqlite_ddl_test::loose::Item> : Table<"items"> {
    Pk<"shop_id", "item_id"> items_pk;
};


using sqlite_ddl_test::loose::Image;
using sqlite_ddl_test::loose::Item;
using sqlite_ddl_test::shop::Order;


// Expected text ---------------------------------------------------------------

namespace {
    constexpr std::string_view image_ddl = R"(CREATE TABLE IF NOT EXISTS images (
    id INTEGER CONSTRAINT images_pk PRIMARY KEY AUTOINCREMENT,
    url TEXT NOT NULL,
    path TEXT NOT NULL,
    CONSTRAINT images_url_key UNIQUE (url),
    CONSTRAINT images_path_key UNIQUE (path)
))";

    constexpr std::string_view image_canonical = R"(CONSTRAINT images_path_key UNIQUE (path)
CONSTRAINT images_url_key UNIQUE (url)
id INTEGER CONSTRAINT images_pk PRIMARY KEY AUTOINCREMENT
path TEXT NOT NULL
url TEXT NOT NULL)";

    constexpr std::string_view order_ddl = R"(CREATE TABLE IF NOT EXISTS orders (
    id INTEGER CONSTRAINT orders_pk PRIMARY KEY AUTOINCREMENT,
    user_id INTEGER NOT NULL,
    status TEXT NOT NULL DEFAULT 'new',
    note TEXT,
    paid INTEGER NOT NULL DEFAULT FALSE,
    total INTEGER NOT NULL DEFAULT 0,
    created TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CONSTRAINT orders_user_fk FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE,
    CONSTRAINT orders_total_check CHECK (total >= 0)
))";

    constexpr std::string_view order_index =
        "CREATE INDEX IF NOT EXISTS orders_status_idx ON orders (status) WHERE status <> ''";

    constexpr std::string_view item_ddl = R"(CREATE TABLE IF NOT EXISTS items (
    shop_id INTEGER NOT NULL,
    item_id INTEGER NOT NULL,
    price TEXT NOT NULL,
    total TEXT NOT NULL,
    blob BLOB NOT NULL,
    meta TEXT NOT NULL,
    weight REAL NOT NULL,
    CONSTRAINT items_pk PRIMARY KEY (shop_id, item_id)
))";
}


// Tables ----------------------------------------------------------------------

static_assert(lite::create_table<Image>() == image_ddl);
static_assert(lite::create_table<Order>() == order_ddl);
static_assert(lite::create_table<Item>() == item_ddl);

static_assert(lite::canonical_declaration<Image>() == image_canonical);

static_assert(lite::index_statements<Image>.empty());
static_assert(lite::index_statements<Order>.size() == 1);
static_assert(lite::index_statements<Order>[0] == order_index);


// Tests -----------------------------------------------------------------------

FLUXMT_TEST_CASE("sqlite ddl: an identity column is an autoincrement primary key", "[sqlite]") {
    CHECK(lite::create_table<Image>() == image_ddl);
    CHECK(lite::canonical_declaration<Image>() == image_canonical);
}

FLUXMT_TEST_CASE("sqlite ddl: the schema is left out and the types follow the affinities", "[sqlite]") {
    CHECK(lite::create_table<Order>() == order_ddl);
    CHECK(lite::index_statements<Order>[0] == order_index);
}

FLUXMT_TEST_CASE("sqlite ddl: a composite key stays a table constraint", "[sqlite]") {
    CHECK(lite::create_table<Item>() == item_ddl);
}
