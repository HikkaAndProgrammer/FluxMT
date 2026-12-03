// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <concepts>
#include <string>
#include <vector>

// fluxmt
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
