// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <string_view>

// ers
#include <erslib/core/hashing/fnv.hpp>

// fluxmt
#include <fluxmt/migration/canonical.hpp>

// test
#include "support/test_case.hpp"


using flux::impl::canonical_sql;


// Compile-time checks ---------------------------------------------------------

static_assert(ers::Fnv1AHash<std::string_view> {}("") == 0xcbf29ce484222325ull);
static_assert(ers::Fnv1AHash<std::string_view> {}("a") == 0xaf63dc4c8601ec8cull);
static_assert(ers::Fnv1AHash<std::string_view> {}("foobar") == 0x85944171f73967e8ull);


// Tests -----------------------------------------------------------------------

FLUXMT_TEST_CASE("canonical: layout does not matter", "[migration]") {
    CHECK(canonical_sql("SELECT 1;") == "select 1;");
    CHECK(canonical_sql("SELECT 1;") == canonical_sql("select  1 ;\n-- x\n"));
    CHECK(canonical_sql("SELECT 1;\r\nSELECT 2;") == canonical_sql("SELECT 1;\nSELECT 2;"));
    CHECK(canonical_sql("SELECT 1;\r\nSELECT 2;") == "select 1;select 2;");

    CHECK(canonical_sql("f(a,b)") == canonical_sql("f ( a , b )"));
    CHECK(canonical_sql("CREATE TABLE T (A INT)") == canonical_sql("create table t ( a int )"));
    CHECK(canonical_sql("CREATE TABLE T (A INT)") == "create table t(a int)");

    CHECK(canonical_sql("\n\n  SELECT 1;\n\n\n") == "select 1;");
    CHECK(canonical_sql("") == "");
    CHECK(canonical_sql(" \t\r\n ") == "");
}

FLUXMT_TEST_CASE("canonical: comments", "[migration]") {
    CHECK(canonical_sql("a /*c*/ b") == "a b");
    CHECK(canonical_sql("a/*c*/b") == "a b");
    CHECK(canonical_sql("/* a /* b */ c */ x") == "x");
    CHECK(canonical_sql("SELECT 1; -- tail") == "select 1;");
    CHECK(canonical_sql("-- one\n-- two\nSELECT 1;") == "select 1;");

    CHECK(canonical_sql("a /* never closed") == "a");
}

FLUXMT_TEST_CASE("canonical: operators do not glue together", "[migration]") {
    CHECK(canonical_sql("a - -b") == "a - -b");
    CHECK(canonical_sql("a / *b") == "a / *b");
    CHECK(canonical_sql("a - -b") != canonical_sql("a --b"));
}

FLUXMT_TEST_CASE("canonical: literals are kept verbatim", "[migration]") {
    CHECK(canonical_sql("SELECT 'A'") == "select 'A'");
    CHECK(canonical_sql("SELECT 'A'") != canonical_sql("SELECT 'a'"));
    CHECK(canonical_sql("SELECT 'a  b'") != canonical_sql("SELECT 'a b'"));

    CHECK(canonical_sql("SELECT 'it''s'") == "select 'it''s'");
    CHECK(canonical_sql("SELECT '-- not a comment'") == "select '-- not a comment'");
    CHECK(canonical_sql("SELECT '/* x */'") == "select '/* x */'");

    CHECK(canonical_sql("SELECT 'abc") == "select 'abc");
}

FLUXMT_TEST_CASE("canonical: escape strings", "[migration]") {
    CHECK(canonical_sql("SELECT E'a\\'b' , 1") == "select e'a\\'b',1");
    CHECK(canonical_sql("SELECT E'a\\'b -- x'") == "select e'a\\'b -- x'");
    CHECK(canonical_sql("SELECT E'A'") == canonical_sql("SELECT e'A'"));
    CHECK(canonical_sql("SELECT E'A'") != canonical_sql("SELECT E'a'"));
}

FLUXMT_TEST_CASE("canonical: quoted identifiers", "[migration]") {
    CHECK(canonical_sql("SELECT \"Foo\"") == "select \"Foo\"");
    CHECK(canonical_sql("SELECT \"Foo\"") != canonical_sql("SELECT \"foo\""));
    CHECK(canonical_sql("SELECT \"a\"\"b\"") == "select \"a\"\"b\"");
}

FLUXMT_TEST_CASE("canonical: dollar quoting", "[migration]") {
    CHECK(canonical_sql("$$ a  b $$") != canonical_sql("$$ a b $$"));
    CHECK(canonical_sql("SELECT $f$ a  b $f$") == "select $f$ a  b $f$");
    CHECK(canonical_sql("SELECT $f$ $$ -- x $f$ , 1") == "select $f$ $$ -- x $f$,1");

    CHECK(canonical_sql("SELECT $1") == "select $1");
    CHECK(canonical_sql("SELECT $1 , $2") == "select $1,$2");
}

FLUXMT_TEST_CASE("canonical: flux directives", "[migration]") {
    CHECK(canonical_sql("-- flux: drop x \n") == canonical_sql("--flux:drop x\n"));
    CHECK(canonical_sql("-- flux: drop x\n") != canonical_sql("-- flux: drop y\n"));
    CHECK(canonical_sql("-- flux: drop x\n") != canonical_sql("-- just a comment\n"));

    CHECK(canonical_sql("  -- flux: drop x\n") == "");
    CHECK(canonical_sql("SELECT 1; -- flux: drop x") == "select 1;");
}
