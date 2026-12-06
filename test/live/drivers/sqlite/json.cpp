// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <chrono>
#include <string>
#include <utility>

// ers
#include <erslib/contrib/json.hpp>

// fluxmt
#include <fluxmt/core/traits/json.hpp>
#include <fluxmt/drivers/sqlite.hpp>

// test
#include "support/drivers/sqlite/db.hpp"
#include "support/test_case.hpp"


using namespace flux::sqlite::orm;

using utl::operator""_json;

using std::string_literals::operator ""s;


// Details ---------------------------------------------------------------------

namespace {
    using namespace std::chrono_literals;
    namespace sq = flux::sqlite;

    sq::Database open_db(const test::TempDb& file) {
        return sq::Database(file.options(), {
            .min_size        = 0,
            .max_size        = 2,
            .acquire_timeout = 500ms
        });
    }

    void create_docs(sq::Database& db) {
        flux::with_query(db, flux::statement_t {
            .text = "CREATE TABLE docs (id INTEGER PRIMARY KEY, doc TEXT NOT NULL)"
        });
    }

    void add(sq::Database& db, utl::Json doc) {
        flux::with_query(db, insert_into("docs") | columns("doc") | values(std::move(doc)));
    }

    void seed(sq::Database& db) {
        create_docs(db);

        add(db, R"({"name":"ann","age":30,"tags":["a","b"]})"_json);
        add(db, R"({"name":"bob","age":25})"_json);
        add(db, R"({"name":"cy","tags":["b"]})"_json);
    }

    std::string minimized(const utl::Json& json) {
        return json.to_string(utl::EFormat::Minimized);
    }
}


// Value -----------------------------------------------------------------------

FLUXMT_TEST_CASE("sqlite json is stored and read as text", "[sqlite][json]") {
    test::TempDb file;
    auto db = open_db(file);

    create_docs(db);
    add(db, R"({"name":"ann","tags":["a","b"]})"_json);

    const auto read = flux::with_query(db, flux::statement_t { .text = "SELECT doc FROM docs" }).one<utl::Json>();

    CHECK(read.at("name").as<std::string>() == "ann");
    CHECK(minimized(read.at("tags")) == R"(["a","b"])");

    const auto raw = flux::with_query(db, flux::statement_t { .text = "SELECT doc FROM docs" }).one<std::string>();

    CHECK(raw.contains(R"("name":"ann")"));
}

FLUXMT_TEST_CASE("sqlite json binds as one text parameter", "[sqlite][json]") {
    test::TempDb file;
    auto db = open_db(file);

    const auto echoed = flux::with_query(db, flux::statement_t {
        .text   = "SELECT ?1",
        .params = { flux::encode(R"({"a":[1,2]})"_json) }
    }).one<utl::Json>();

    CHECK(minimized(echoed) == R"({"a":[1,2]})");
}

FLUXMT_TEST_CASE("sqlite json reads a nullable column as maybe", "[sqlite][json]") {
    test::TempDb file;
    auto db = open_db(file);

    const auto none = flux::with_query(db, flux::statement_t { .text = "SELECT NULL" }).one<ers::maybe<utl::Json>>();

    CHECK_FALSE(none);

    const auto some = flux::with_query(db, flux::statement_t { .text = "SELECT '[1]'" }).one<ers::maybe<utl::Json>>();

    REQUIRE(some);
    CHECK(minimized(*some) == "[1]");
}

FLUXMT_TEST_CASE("sqlite json reports a column that is not a document", "[sqlite][json]") {
    test::TempDb file;
    auto db = open_db(file);

    const auto result = flux::with_query(db, flux::statement_t { .text = "SELECT 'not json'" });

    const auto r = result.try_one<utl::Json>();

    REQUIRE_FALSE(r);
    CHECK(r.error().code() == flux::EReadError::MalformedCell);
}


// Fields ----------------------------------------------------------------------

FLUXMT_TEST_CASE("sqlite json_text filters by a field", "[sqlite][json]") {
    test::TempDb file;
    auto db = open_db(file);
    seed(db);

    const auto found = flux::with_query(db, select_from("docs") | where(json_text(col("doc"), "name") == "ann"s));

    CHECK(found.native().rows.size() == 1);

    const auto adults = flux::with_query(db, select_from("docs") | where(json_text(col("doc"), "age") > 26));

    CHECK(adults.native().rows.size() == 1);
}

FLUXMT_TEST_CASE("sqlite json_get reads a document and an array item", "[sqlite][json]") {
    test::TempDb file;
    auto db = open_db(file);
    seed(db);

    const auto tags = flux::with_query(db, select_from("docs")
        | columns(json_get(col("doc"), "tags"))
        | where(col("id") == 1)).one<utl::Json>();

    CHECK(minimized(tags) == R"(["a","b"])");

    const auto first = flux::with_query(db, select_from("docs")
        | columns(json_get(json_get(col("doc"), "tags"), 0))
        | where(col("id") == 1)).one<utl::Json>();

    CHECK(first.as<std::string>() == "a");
}

FLUXMT_TEST_CASE("sqlite json_get gives NULL for a field that is not there", "[sqlite][json]") {
    test::TempDb file;
    auto db = open_db(file);
    seed(db);

    const auto missing = flux::with_query(db, select_from("docs")
        | columns(json_get(col("doc"), "age"))
        | where(col("id") == 3)).one<ers::maybe<utl::Json>>();

    CHECK_FALSE(missing);
}


// Builders --------------------------------------------------------------------

FLUXMT_TEST_CASE("sqlite json_object and json_array build documents", "[sqlite][json]") {
    test::TempDb file;
    auto db = open_db(file);
    seed(db);

    const auto object = flux::with_query(db, select_from("docs")
        | columns(json_object("id", col("id"), "name", json_text(col("doc"), "name")))
        | where(col("id") == 2)).one<utl::Json>();

    CHECK(object.at("id").as<ers::i64>() == 2);
    CHECK(object.at("name").as<std::string>() == "bob");

    const auto array = flux::with_query(db, flux::statement_t { .text = "SELECT json_array(1, 'x', NULL)" }).one<utl::Json>();

    CHECK(minimized(array) == R"([1,"x",null])");
}
