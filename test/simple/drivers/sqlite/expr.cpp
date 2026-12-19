// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <string>
#include <vector>

// ers
#include <erslib/contrib/json.hpp>

// fluxmt
#include <fluxmt/traits/json.hpp>
#include <fluxmt/sql.hpp>
#include <fluxmt/drivers/sqlite.hpp>

// test
#include "support/test_case.hpp"


using namespace flux::orm;


namespace {
    std::string sql_of(const flux::sql::Expr& expr) {
        flux::ext::SqlContext ctx(flux::sqlite::dialect());

        return expr.render(ctx) ? ctx.text : "<error>";
    }
}


FLUXMT_TEST_CASE("sqlite expr placeholders", "[sqlite]") {
    CHECK(sql_of(col("a") > 1 && col("b") == "x") == "a > ?1 AND b = ?2");
}

FLUXMT_TEST_CASE("sqlite expr falls back where it lacks a feature", "[sqlite]") {
    CHECK(sql_of(col("a").ilike("x%")) == "flux_lower(a) LIKE flux_lower(?1) ESCAPE '\\'");
    CHECK(sql_of(col("a").any(std::vector<int>{ 1, 2 })) == "a IN (?1, ?2)");
    CHECK(sql_of(col("a").any(std::vector<int>{})) == "FALSE");
    CHECK(sql_of(col("a").cast("text") == col("b")) == "CAST(a AS text) = b");
}

FLUXMT_TEST_CASE("sqlite expr spells functions its own way", "[sqlite]") {
    CHECK(sql_of(now()) == "CURRENT_TIMESTAMP");
    CHECK(sql_of(col("a") < now()) == "a < CURRENT_TIMESTAMP");
    CHECK(sql_of(greatest(col("a"), col("b"))) == "max(a, b)");
    CHECK(sql_of(least(col("a"), col("b"), 3)) == "min(a, b, ?1)");
    CHECK(sql_of(coalesce(col("a"), 0)) == "coalesce(a, ?1)");
}

FLUXMT_TEST_CASE("sqlite expr refuses greatest and least of one argument", "[sqlite]") {
    flux::ext::SqlContext ctx(flux::sqlite::dialect());

    const auto r = greatest(col("a")).render(ctx);

    REQUIRE(!r);
    CHECK(r.error().code() == flux::EQueryError::Unsupported);
}

FLUXMT_TEST_CASE("sqlite expr spreads an array into parameters", "[sqlite]") {
    flux::ext::SqlContext ctx(flux::sqlite::dialect());

    REQUIRE((col("a").any(std::vector<int>{ 1, 2 })).render(ctx));
    REQUIRE(ctx.params() == std::vector<flux::Value>{ 1, 2 });
}

FLUXMT_TEST_CASE("sqlite expr quotes reserved words", "[sqlite]") {
    CHECK(sql_of(col("order") == 1) == "\"order\" = ?1");
    CHECK(sql_of(col("t", "key") == 1) == "t.\"key\" = ?1");
    CHECK(sql_of(col("user") == 1) == "user = ?1");
    CHECK(sql_of(col("created_at") == 1) == "created_at = ?1");
}

FLUXMT_TEST_CASE("sqlite expr tests an empty array as a constant", "[sqlite]") {
    CHECK(sql_of(empty_array(std::vector<int>{})) == "TRUE");
    CHECK(sql_of(empty_array(std::vector<int>{ 1 })) == "FALSE");
}

FLUXMT_TEST_CASE("sqlite expr any_or_empty keeps every row for an empty array", "[sqlite]") {
    CHECK(sql_of(any_or_empty(col("id"), std::vector<int>{})) == "TRUE OR FALSE");

    flux::ext::SqlContext ctx(flux::sqlite::dialect());

    REQUIRE(any_or_empty(col("id"), std::vector<int>{ 1, 2 }).render(ctx));
    CHECK(ctx.text == "FALSE OR id IN (?1, ?2)");
    CHECK(ctx.params() == std::vector<flux::Value>{ 1, 2 });
}


// Json ------------------------------------------------------------------------

FLUXMT_TEST_CASE("sqlite expr reads a json field", "[sqlite][json]") {
    CHECK(sql_of(json_get(col("doc"), "name")) == "doc -> CAST(?1 AS text)");
    CHECK(sql_of(json_get(col("doc"), 0)) == "doc -> CAST(?1 AS integer)");
    CHECK(sql_of(json_text(col("doc"), "name")) == "doc ->> CAST(?1 AS text)");
    CHECK(sql_of(json_get(col("doc"), col("k"))) == "doc -> k");
}

FLUXMT_TEST_CASE("sqlite expr compares a json field without extra brackets", "[sqlite][json]") {
    CHECK(sql_of(json_text(col("doc"), "name") == "ann") == "doc ->> CAST(?1 AS text) = ?2");
}

FLUXMT_TEST_CASE("sqlite expr brackets a json field of a json field", "[sqlite][json]") {
    CHECK(sql_of(json_get(json_get(col("doc"), "a"), "b")) == "(doc -> CAST(?1 AS text)) -> CAST(?2 AS text)");
}

FLUXMT_TEST_CASE("sqlite expr keeps the json builder names", "[sqlite][json]") {
    CHECK(sql_of(json_object(col("k"), col("v"))) == "json_object(k, v)");
    CHECK(sql_of(json_object("k", col("id"))) == "json_object(CAST(?1 AS text), id)");
    CHECK(sql_of(json_array(1, 2)) == "json_array(?1, ?2)");
}

FLUXMT_TEST_CASE("sqlite expr sends a json document as one parameter", "[sqlite][json]") {
    flux::ext::SqlContext ctx(flux::sqlite::dialect());

    REQUIRE((col("doc") == utl::from_string<utl::Json>(R"({"a":1})")).render(ctx));
    CHECK(ctx.text == "doc = ?1");

    REQUIRE(ctx.params().size() == 1);
    CHECK(ctx.params()[0] == flux::Value(flux::custom_value_t { .type = "json", .text = R"({"a":1})" }));
}
