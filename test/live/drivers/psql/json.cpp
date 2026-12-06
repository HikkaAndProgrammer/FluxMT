// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <string>
#include <utility>
#include <vector>

// ers
#include <erslib/contrib/json.hpp>

// fluxmt
#include <fluxmt/core/traits/json.hpp>
#include <fluxmt/drivers/psql.hpp>

// test
#include "support/drivers/psql/live.hpp"
#include "support/test_case.hpp"


using namespace flux::psql::orm;

using utl::operator""_json;

using std::string_literals::operator ""s;


// Details ---------------------------------------------------------------------

namespace {
    namespace psql = flux::impl::psql;
    using test::live::Sandbox;

    std::string docs_of(const Sandbox& sb) {
        return sb.schema() + ".docs";
    }

    void add(Sandbox& sb, utl::Json doc, std::string body) {
        flux::with_query(sb.db(), insert_into(docs_of(sb))
            | columns("doc", "body")
            | values(std::move(doc), std::move(body)));
    }

    void seed(Sandbox& sb) {
        flux::with_tx(sb.db(), [&](pqxx::work& tx) {
            tx.exec(sb.sql(R"(
                CREATE TABLE @.docs (
                    id   int   GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
                    doc  jsonb NOT NULL,
                    body text  NOT NULL
                )
            )"));
        }, "schema");

        add(sb, R"({"name":"ann","age":30,"tags":["a","b"]})"_json, "the quick brown fox");
        add(sb, R"({"name":"bob","age":25})"_json, "a lazy dog");
        add(sb, R"({"name":"cy","tags":["b"]})"_json, "quick quick fox jumps");
    }

    template<typename Condition>
    size_t count_where(Sandbox& sb, Condition&& condition) {
        return flux::with_query(sb.db(), select_from(docs_of(sb)) | where(std::forward<Condition>(condition))).native().size();
    }

    std::string minimized(const utl::Json& json) {
        return json.to_string(utl::EFormat::Minimized);
    }
}


// Value -----------------------------------------------------------------------

FLUXMT_TEST_CASE("psql json round trips through jsonb", "[psql][json]") {
    Sandbox sb;
    seed(sb);

    const auto doc = flux::with_query(sb.db(), select_from(docs_of(sb))
        | columns("doc")
        | where(col("id") == 1)).one<utl::Json>();

    CHECK(doc.at("name").as<std::string>() == "ann");
    CHECK(doc.at("age").as<ers::i64>() == 30);
    CHECK(minimized(doc.at("tags")) == R"(["a","b"])");
}

FLUXMT_TEST_CASE("psql json reads an array of jsonb", "[psql][json]") {
    Sandbox sb;

    const auto docs = flux::with_query(sb.db(), flux::statement_t {
        .text = "SELECT ARRAY['{\"a\":1}'::jsonb, '[2]'::jsonb]"
    }).one<std::vector<utl::Json>>();

    REQUIRE(docs.size() == 2);
    CHECK(minimized(docs[0]) == R"({"a":1})");
    CHECK(minimized(docs[1]) == "[2]");
}

FLUXMT_TEST_CASE("psql json reads json and jsonb alike", "[psql][json]") {
    Sandbox sb;

    const auto plain = flux::with_query(sb.db(), flux::statement_t { .text = R"(SELECT '{"a": 1}'::json)" }).one<utl::Json>();
    const auto binary = flux::with_query(sb.db(), flux::statement_t { .text = R"(SELECT '{"a": 1}'::jsonb)" }).one<utl::Json>();

    CHECK(minimized(plain) == R"({"a":1})");
    CHECK(minimized(binary) == R"({"a":1})");
}

FLUXMT_TEST_CASE("psql json binds as one text parameter", "[psql][json]") {
    Sandbox sb;

    const auto echoed = flux::with_query(sb.db(), flux::statement_t {
        .text   = "SELECT $1::jsonb",
        .params = { flux::encode(R"({"a":[1,2]})"_json) }
    }).one<utl::Json>();

    CHECK(minimized(echoed) == R"({"a":[1,2]})");
}


// Fields ----------------------------------------------------------------------

FLUXMT_TEST_CASE("psql json_text filters by a field", "[psql][json]") {
    Sandbox sb;
    seed(sb);

    CHECK(count_where(sb, json_text(col("doc"), "name") == "bob"s) == 1);
    CHECK(count_where(sb, json_text(col("doc"), "name") == "nobody"s) == 0);
    CHECK(count_where(sb, json_text(col("doc"), "age").cast("int") > 26) == 1);
}

FLUXMT_TEST_CASE("psql json_get goes into an array", "[psql][json]") {
    Sandbox sb;
    seed(sb);

    CHECK(count_where(sb, json_text(json_get(col("doc"), "tags"), 0) == "a"s) == 1);
    CHECK(count_where(sb, json_text(json_get(col("doc"), "tags"), 0) == "b"s) == 1);
}

FLUXMT_TEST_CASE("psql json contains a document", "[psql][json]") {
    Sandbox sb;
    seed(sb);

    CHECK(count_where(sb, col("doc").contains(R"({"tags":["b"]})"_json)) == 2);
    CHECK(count_where(sb, col("doc").contains(R"({"name":"bob"})"_json)) == 1);
    CHECK(count_where(sb, col("doc").contains(R"({"name":"nobody"})"_json)) == 0);
}

FLUXMT_TEST_CASE("psql json tests keys and paths", "[psql][json]") {
    Sandbox sb;
    seed(sb);

    CHECK(count_where(sb, psql::json_has(col("doc"), "age")) == 2);
    CHECK(count_where(sb, psql::json_has(col("doc"), "tags")) == 2);
    CHECK(count_where(sb, psql::json_has_any(col("doc"), std::vector<std::string> { "age", "tags" })) == 3);
    CHECK(count_where(sb, psql::json_has_all(col("doc"), std::vector<std::string> { "age", "tags" })) == 1);

    CHECK(count_where(sb, psql::json_text_at_path(col("doc"), "tags", "0") == "a"s) == 1);
}


// Builders --------------------------------------------------------------------

FLUXMT_TEST_CASE("psql json_object builds a document", "[psql][json]") {
    Sandbox sb;
    seed(sb);

    const auto object = flux::with_query(sb.db(), select_from(docs_of(sb))
        | columns(json_object(val("id").cast("text"), col("id"), val("name").cast("text"), json_text(col("doc"), "name")))
        | where(col("id") == 2)).one<utl::Json>();

    CHECK(object.at("id").as<ers::i64>() == 2);
    CHECK(object.at("name").as<std::string>() == "bob");
}


// Search ----------------------------------------------------------------------

FLUXMT_TEST_CASE("psql search matches a text", "[psql][search]") {
    Sandbox sb;
    seed(sb);

    const auto vector = psql::to_tsvector("english", col("body"));

    CHECK(count_where(sb, psql::ts_match(vector, psql::plainto_tsquery("english", "quick fox"))) == 2);
    CHECK(count_where(sb, psql::ts_match(vector, psql::plainto_tsquery("english", "lazy"))) == 1);
    CHECK(count_where(sb, psql::ts_match(vector, psql::plainto_tsquery("english", "cat"))) == 0);
}

FLUXMT_TEST_CASE("psql search understands a web search and a phrase", "[psql][search]") {
    Sandbox sb;
    seed(sb);

    const auto vector = psql::to_tsvector("english", col("body"));

    CHECK(count_where(sb, psql::ts_match(vector, psql::websearch_to_tsquery("english", "quick -brown"))) == 1);
    CHECK(count_where(sb, psql::ts_match(vector, psql::phraseto_tsquery("english", "quick brown"))) == 1);
    CHECK(count_where(sb, psql::ts_match(vector, psql::phraseto_tsquery("english", "brown quick"))) == 0);
}

FLUXMT_TEST_CASE("psql search ranks a text", "[psql][search]") {
    Sandbox sb;
    seed(sb);

    const auto ranks = flux::with_query(sb.db(), select_from(docs_of(sb))
        | columns(psql::ts_rank(psql::to_tsvector("english", col("body")), psql::plainto_tsquery("english", "quick")))
        | order_by("id"));

    REQUIRE(ranks.native().size() == 3);

    CHECK(ranks.native()[0][0].as<double>() > 0);
    CHECK(ranks.native()[1][0].as<double>() == 0);
    CHECK(ranks.native()[2][0].as<double>() > ranks.native()[0][0].as<double>());
}
