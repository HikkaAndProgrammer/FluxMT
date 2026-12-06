// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <concepts>
#include <string>
#include <vector>

// ers
#include <erslib/contrib/json.hpp>

// fluxmt
#include <fluxmt/core/traits/json.hpp>
#include <fluxmt/drivers/psql.hpp>
#include <fluxmt/sql.hpp>

// test
#include "support/test_case.hpp"


using namespace flux::orm;


namespace {
    std::string sql_of(const flux::sql::Expr& expr) {
        flux::ext::SqlContext ctx(flux::psql::dialect());

        return expr.render(ctx) ? ctx.text : "<error>";
    }
}


FLUXMT_TEST_CASE("psql expr placeholders", "[psql]") {
    CHECK(sql_of(col("a") > 1 && col("b") == "x") == "a > $1 AND b = $2");
}

FLUXMT_TEST_CASE("psql expr uses its capabilities", "[psql]") {
    CHECK(sql_of(col("a").ilike("x%")) == "a ILIKE $1");
    CHECK(sql_of(col("a").any(std::vector<int>{ 1, 2 })) == "a = ANY($1)");
    CHECK(sql_of(col("a").cast("uuid") == col("b")) == "a::uuid = b");
    CHECK(sql_of((col("a") + col("b")).cast("int") > 1) == "(a + b)::int > $1");
}

FLUXMT_TEST_CASE("psql expr keeps function names", "[psql]") {
    CHECK(sql_of(now()) == "now()");
    CHECK(sql_of(greatest(col("a"), col("b"))) == "greatest(a, b)");
    CHECK(sql_of(least(col("a"), 3)) == "least(a, $1)");
}

FLUXMT_TEST_CASE("psql expr binds an array as one parameter", "[psql]") {
    flux::ext::SqlContext ctx(flux::psql::dialect());

    REQUIRE((col("a").any(std::vector<int>{ 1, 2 })).render(ctx));
    REQUIRE(ctx.params().size() == 1);
    REQUIRE(ctx.params()[0] == flux::Value(flux::value_array_t{ 1, 2 }));
}

FLUXMT_TEST_CASE("psql expr quotes reserved words", "[psql]") {
    CHECK(sql_of(col("user") == 1) == "\"user\" = $1");
    CHECK(sql_of(col("t", "order") == 1) == "t.\"order\" = $1");
    CHECK(sql_of(col("created_at") == 1) == "created_at = $1");
}

FLUXMT_TEST_CASE("psql expr writes the aggregates only PostgreSQL has", "[psql]") {
    namespace psql = flux::psql::orm;

    CHECK(sql_of(psql::corr_of("y", "x")) == "corr(y, x)");
    CHECK(sql_of(psql::string_agg("name", ", ")) == "string_agg(name, $1)");
    CHECK(sql_of(psql::array_agg_of("id")) == "array_agg(id)");
    CHECK(sql_of(psql::bool_and_of("ok")) == "bool_and(ok)");
    CHECK(sql_of(psql::stddev_of("price")) == "stddev(price)");
    CHECK(sql_of(psql::percentile_cont(0.5, { "price" })) == "percentile_cont($1) WITHIN GROUP (ORDER BY price)");
    CHECK(sql_of(psql::percentile_disc(0.9, { "price" })) == "percentile_disc($1) WITHIN GROUP (ORDER BY price)");
    CHECK(sql_of(psql::mode_of({ "a" })) == "mode() WITHIN GROUP (ORDER BY a)");
    CHECK(sql_of(psql::json_rows("items", { "position" })) == "json_agg(row_to_json(items) ORDER BY position)");
    CHECK(sql_of(psql::mode_of({})) == "<error>");

    STATIC_REQUIRE(std::same_as<decltype(psql::percentile_cont(0.5, { "a" })), flux::sql::Expr>);
}

FLUXMT_TEST_CASE("psql expr tests an empty array through cardinality", "[psql]") {
    CHECK(sql_of(empty_array(std::vector<ers::i64>{})) == "cardinality($1::BIGINT[]) = 0");
    CHECK(sql_of(empty_array(std::vector<std::string>{})) == "cardinality($1::TEXT[]) = 0");
    CHECK(sql_of(empty_array(std::vector<int>{}, "UUID")) == "cardinality($1::UUID[]) = 0");
}

FLUXMT_TEST_CASE("psql expr any_or_empty binds the array once", "[psql]") {
    flux::ext::SqlContext ctx(flux::psql::dialect());

    REQUIRE(any_or_empty(col("id"), std::vector<int>{ 1, 2 }).render(ctx));
    CHECK(ctx.text == "cardinality($1::INTEGER[]) = 0 OR id = ANY($1)");
    CHECK(ctx.params().size() == 1);

    CHECK(sql_of(any_or_empty(col("id"), std::vector<int>{ 1 }) && col("a") == 1)
        == "(cardinality($1::INTEGER[]) = 0 OR id = ANY($1)) AND a = $2");
}


// Json ------------------------------------------------------------------------

FLUXMT_TEST_CASE("psql expr reads a json field", "[psql][json]") {
    CHECK(sql_of(json_get(col("doc"), "name")) == "doc -> $1::text");
    CHECK(sql_of(json_get(col("doc"), 0)) == "doc -> $1::integer");
    CHECK(sql_of(json_text(col("doc"), "name")) == "doc ->> $1::text");
    CHECK(sql_of(json_get(col("doc"), col("k"))) == "doc -> k");
}

FLUXMT_TEST_CASE("psql expr compares a json field without extra brackets", "[psql][json]") {
    CHECK(sql_of(json_text(col("doc"), "name") == "ann") == "doc ->> $1::text = $2");
    CHECK(sql_of(json_text(col("doc"), "name") == "ann" && col("a") > 1) == "doc ->> $1::text = $2 AND a > $3");
}

FLUXMT_TEST_CASE("psql expr brackets a json field of a json field", "[psql][json]") {
    CHECK(sql_of(json_get(json_get(col("doc"), "a"), "b")) == "(doc -> $1::text) -> $2::text");
    CHECK(sql_of(json_text(json_get(col("doc"), "tags"), 0) == "a") == "(doc -> $1::text) ->> $2::integer = $3");
}

FLUXMT_TEST_CASE("psql expr binds the key of a json field as a parameter", "[psql][json]") {
    flux::ext::SqlContext ctx(flux::psql::dialect());

    REQUIRE(json_get(col("doc"), "name").render(ctx));
    REQUIRE(ctx.params().size() == 1);
    CHECK(ctx.params()[0] == flux::Value(std::string("name")));
}

FLUXMT_TEST_CASE("psql expr spells the json builders its own way", "[psql][json]") {
    CHECK(sql_of(json_object(col("k"), col("v"))) == "jsonb_build_object(k, v)");
    CHECK(sql_of(json_object("k", col("id"))) == "jsonb_build_object($1::text, id)");
    CHECK(sql_of(json_array(1, 2)) == "jsonb_build_array($1, $2)");
}

FLUXMT_TEST_CASE("psql expr sends a json document as one parameter", "[psql][json]") {
    flux::ext::SqlContext ctx(flux::psql::dialect());

    REQUIRE(col("doc").contains(utl::from_string<utl::Json>(R"({"a":1})")).render(ctx));
    CHECK(ctx.text == "doc @> $1");

    REQUIRE(ctx.params().size() == 1);
    CHECK(ctx.params()[0] == flux::Value(flux::custom_value_t { .type = "json", .text = R"({"a":1})" }));
}

FLUXMT_TEST_CASE("psql expr writes the json functions only PostgreSQL has", "[psql][json]") {
    namespace psql = flux::impl::psql;

    CHECK(sql_of(psql::json_has(col("doc"), "tags")) == "jsonb_exists(doc, $1)");
    CHECK(sql_of(psql::json_has_any(col("doc"), std::vector<std::string>{ "a", "b" })) == "jsonb_exists_any(doc, $1)");
    CHECK(sql_of(psql::json_has_all(col("doc"), std::vector<std::string>{ "a", "b" })) == "jsonb_exists_all(doc, $1)");
    CHECK(sql_of(psql::json_at_path(col("doc"), "a", "b")) == "jsonb_extract_path(doc, $1, $2)");
    CHECK(sql_of(psql::json_text_at_path(col("doc"), "a", 1)) == "jsonb_extract_path_text(doc, $1, $2)");
}


// Search ----------------------------------------------------------------------

FLUXMT_TEST_CASE("psql expr casts the search configuration", "[psql][search]") {
    namespace psql = flux::impl::psql;

    CHECK(sql_of(psql::to_tsvector("english", col("body"))) == "to_tsvector($1::regconfig, body)");
    CHECK(sql_of(psql::plainto_tsquery("english", "x")) == "plainto_tsquery($1::regconfig, $2)");
    CHECK(sql_of(psql::phraseto_tsquery("english", "x")) == "phraseto_tsquery($1::regconfig, $2)");
    CHECK(sql_of(psql::websearch_to_tsquery("english", "x")) == "websearch_to_tsquery($1::regconfig, $2)");
}

FLUXMT_TEST_CASE("psql expr takes the search configuration from a column", "[psql][search]") {
    namespace psql = flux::impl::psql;

    CHECK(sql_of(psql::to_tsvector(col("cfg"), col("body"))) == "to_tsvector(cfg, body)");
}

FLUXMT_TEST_CASE("psql expr matches and ranks a text", "[psql][search]") {
    namespace psql = flux::impl::psql;

    const auto vector = psql::to_tsvector("english", col("body"));
    const auto query = psql::plainto_tsquery("english", "quick fox");

    CHECK(sql_of(psql::ts_match(vector, query))
        == "to_tsvector($1::regconfig, body) @@ plainto_tsquery($2::regconfig, $3)");

    CHECK(sql_of(psql::ts_rank(vector, query))
        == "ts_rank(to_tsvector($1::regconfig, body), plainto_tsquery($2::regconfig, $3))");

    CHECK(sql_of(psql::ts_match(vector, query) && col("a") == 1)
        == "to_tsvector($1::regconfig, body) @@ plainto_tsquery($2::regconfig, $3) AND a = $4");
}
