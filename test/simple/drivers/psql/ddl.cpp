// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <string>
#include <string_view>

// ers
#include <erslib/core/hashing/fnv.hpp>
#include <erslib/core/type/fixed_string.hpp>
#include <erslib/core/type/general.hpp>
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/time.hpp>

// fluxmt
#include <fluxmt/drivers/psql/ddl.hpp>

// test
#include "support/test_case.hpp"


namespace psql = flux::impl::psql;


// Details ---------------------------------------------------------------------

namespace ddl_test::shop {
    struct Schema : flux::reflect::Schema<"shop"> {
        flux::reflect::Extension<"pg_trgm"> pg_trgm;
        flux::reflect::Extension<"unaccent"> unaccent;
    };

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

    struct User {
        ers::u32 id;
        std::string email;
    };
}

namespace ddl_test::loose {
    struct Image {
        ers::u32 id;
        std::string url;
        std::string path;
    };

    struct SearchItem {
        ers::u32 item_id;
        flux::tsvector document;
    };

    struct Titled {
        ers::u32 id;

        [[=flux::Column<"descr">]]
        ers::maybe<std::string> description;

        [[=flux::Column<"", "VARCHAR(120)">]]
        std::string title;
    };
}


template<>
struct flux::reflect::Declaration<ddl_test::shop::Order> : Table<"orders", ddl_test::shop::Schema> {
    Pk<"id"> orders_pk;
    Identity<"id"> id_identity;
    Fk<"user_id", "users", "id", EActionOnDelete::Cascade> orders_user_fk;
    Check<"total >= 0"> orders_total_check;
    Default<"status", ers::fixed_string("new")> status_default;
    Default<"paid", false> paid_default;
    Default<"total", 0> total_default;
    Default<"created", raw_sql<"now()">> created_default;
    Index<EIndexMethod::Gin, "status gin_trgm_ops", "status <> ''"> orders_status_trgm;
};

template<>
struct flux::reflect::Declaration<ddl_test::shop::User> : Table<"users", ddl_test::shop::Schema> {
    Pk<"id"> users_pk;
    Unique<"email"> users_email_key;
};

template<>
struct flux::reflect::Declaration<ddl_test::loose::Image> : Table<"images"> {
    Pk<"id"> images_pk;
    Unique<"url"> images_url_key;
    Unique<"path"> images_path_key;
};

template<>
struct flux::reflect::Declaration<ddl_test::loose::SearchItem> : Table<"search_items"> {
    Unique<"item_id"> search_items_item_unique;
    Index<EIndexMethod::Gin, "document"> search_items_document;
};

template<>
struct flux::reflect::Declaration<ddl_test::loose::Titled> : Table<"titled"> {
    Pk<"id"> titled_pk;
};


using ddl_test::loose::Image;
using ddl_test::loose::SearchItem;
using ddl_test::loose::Titled;
using ddl_test::shop::Order;
using ddl_test::shop::User;


// Expected text ---------------------------------------------------------------

namespace {
    constexpr std::string_view image_ddl = R"(CREATE TABLE IF NOT EXISTS images (
    id INTEGER GENERATED ALWAYS AS IDENTITY,
    url TEXT NOT NULL,
    path TEXT NOT NULL,
    CONSTRAINT images_pk PRIMARY KEY (id),
    CONSTRAINT images_url_key UNIQUE (url),
    CONSTRAINT images_path_key UNIQUE (path)
))";

    constexpr std::string_view image_canonical = R"(CONSTRAINT images_path_key UNIQUE (path)
CONSTRAINT images_pk PRIMARY KEY (id)
CONSTRAINT images_url_key UNIQUE (url)
id INTEGER GENERATED ALWAYS AS IDENTITY
path TEXT NOT NULL
url TEXT NOT NULL)";

    constexpr std::string_view user_ddl = R"(CREATE TABLE IF NOT EXISTS shop.users (
    id INTEGER GENERATED ALWAYS AS IDENTITY,
    email TEXT NOT NULL,
    CONSTRAINT users_pk PRIMARY KEY (id),
    CONSTRAINT users_email_key UNIQUE (email)
))";

    constexpr std::string_view order_ddl = R"(CREATE TABLE IF NOT EXISTS shop.orders (
    id INTEGER GENERATED ALWAYS AS IDENTITY,
    user_id INTEGER NOT NULL,
    status TEXT NOT NULL DEFAULT 'new',
    note TEXT,
    paid BOOLEAN NOT NULL DEFAULT FALSE,
    total BIGINT NOT NULL DEFAULT 0,
    created TIMESTAMPTZ NOT NULL DEFAULT now(),
    CONSTRAINT orders_pk PRIMARY KEY (id),
    CONSTRAINT orders_user_fk FOREIGN KEY (user_id) REFERENCES shop.users (id) ON DELETE CASCADE,
    CONSTRAINT orders_total_check CHECK (total >= 0)
))";

    constexpr std::string_view order_index =
        "CREATE INDEX IF NOT EXISTS orders_status_trgm ON shop.orders USING gin (status gin_trgm_ops) WHERE status <> ''";

    constexpr std::string_view search_ddl = R"(CREATE TABLE IF NOT EXISTS search_items (
    item_id INTEGER NOT NULL,
    document TSVECTOR NOT NULL,
    CONSTRAINT search_items_item_unique UNIQUE (item_id)
))";

    constexpr std::string_view search_index =
        "CREATE INDEX IF NOT EXISTS search_items_document ON search_items USING gin (document)";

    constexpr std::string_view titled_ddl = R"(CREATE TABLE IF NOT EXISTS titled (
    id INTEGER GENERATED ALWAYS AS IDENTITY,
    descr TEXT,
    title VARCHAR(120) NOT NULL,
    CONSTRAINT titled_pk PRIMARY KEY (id)
))";
}


// Tables ----------------------------------------------------------------------

static_assert(psql::create_table<Image>() == image_ddl);
static_assert(psql::create_table<User>() == user_ddl);
static_assert(psql::create_table<Order>() == order_ddl);
static_assert(psql::create_table<SearchItem>() == search_ddl);
static_assert(psql::create_table<Titled>() == titled_ddl);

static_assert(psql::canonical_declaration<Image>() == image_canonical);


// Indexes and schemas ---------------------------------------------------------

static_assert(psql::index_statements<Image>.empty());
static_assert(psql::index_statements<Order>.size() == 1);
static_assert(psql::index_statements<Order>[0] == order_index);
static_assert(psql::index_statements<SearchItem>.size() == 1);
static_assert(psql::index_statements<SearchItem>[0] == search_index);

static_assert(psql::create_schema<ddl_test::shop::Schema>() == "CREATE SCHEMA IF NOT EXISTS shop");

static_assert(psql::extension_statements<ddl_test::shop::Schema>.size() == 2);
static_assert(psql::extension_statements<ddl_test::shop::Schema>[0] == "CREATE EXTENSION IF NOT EXISTS pg_trgm");
static_assert(psql::extension_statements<ddl_test::shop::Schema>[1] == "CREATE EXTENSION IF NOT EXISTS unaccent");

static_assert(psql::schema_ddl<ddl_test::shop::Schema>.size() == 3);
static_assert(psql::schema_ddl<ddl_test::shop::Schema>[0] == "CREATE SCHEMA IF NOT EXISTS shop");
static_assert(psql::schema_ddl<ddl_test::shop::Schema>[1] == user_ddl);
static_assert(psql::schema_ddl<ddl_test::shop::Schema>[2] == order_ddl);


// Declarations ----------------------------------------------------------------

namespace {
    constexpr auto image_declaration = psql::table_declaration<Image>();
}

static_assert(image_declaration.name == "images");
static_assert(image_declaration.ddl == image_ddl);
static_assert(image_declaration.text == image_canonical);
static_assert(image_declaration.indexes.empty());
static_assert(image_declaration.hash == ers::Fnv1AHash<std::string_view> {}(image_canonical));

static_assert(psql::table_declarations<ddl_test::shop::Schema>.size() == 2);
static_assert(psql::table_declarations<ddl_test::shop::Schema>[0].name == "shop.users");
static_assert(psql::table_declarations<ddl_test::shop::Schema>[1].name == "shop.orders");
static_assert(psql::table_declarations<ddl_test::shop::Schema>[1].indexes.size() == 1);


// Tests -----------------------------------------------------------------------

FLUXMT_TEST_CASE("psql ddl: a table with identity and constraints", "[psql]") {
    CHECK(psql::create_table<Image>() == image_ddl);
    CHECK(psql::canonical_declaration<Image>() == image_canonical);
}

FLUXMT_TEST_CASE("psql ddl: defaults, nullable columns and foreign keys", "[psql]") {
    CHECK(psql::create_table<Order>() == order_ddl);
    CHECK(psql::index_statements<Order>[0] == order_index);
}

FLUXMT_TEST_CASE("psql ddl: schema statements follow the foreign keys", "[psql]") {
    CHECK(psql::schema_ddl<ddl_test::shop::Schema>.size() == 3);
    CHECK(psql::schema_ddl<ddl_test::shop::Schema>[1] == user_ddl);
}
