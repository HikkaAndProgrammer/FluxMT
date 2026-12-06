// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <string>

// fluxmt
#include <fluxmt/core/scaled.hpp>
#include <fluxmt/drivers/sqlite.hpp>

// test
#include "support/drivers/sqlite/target.hpp"
#include "support/live/read_suite.hpp"
#include "support/test_case.hpp"


using test::live::sqlite_target;

using namespace flux::sqlite::orm;


// Shared body -----------------------------------------------------------------

FLUXMT_TEST_CASE("sqlite read: every value round trips", "[sqlite]") {
    test::live::read::check_roundtrip<sqlite_target>();
}

FLUXMT_TEST_CASE("sqlite read: unsupported parameters are refused", "[sqlite]") {
    test::live::read::check_refusals<sqlite_target>();
}

FLUXMT_TEST_CASE("sqlite read: shapes", "[sqlite]") {
    test::live::read::check_shapes<sqlite_target>();
}

FLUXMT_TEST_CASE("sqlite read: views", "[sqlite]") {
    test::live::read::check_views<sqlite_target>();
}

FLUXMT_TEST_CASE("sqlite read: errors", "[sqlite]") {
    test::live::read::check_errors<sqlite_target>();
}


// Affinity --------------------------------------------------------------------

FLUXMT_TEST_CASE("sqlite read: a NUMERIC column turns exact decimals into floats", "[sqlite]") {
    test::live::sqlite_fixture fx;

    sqlite_target::run(fx, "CREATE TABLE amounts (id INTEGER PRIMARY KEY, exact TEXT, loose NUMERIC)");

    flux::with_query(fx.db, insert_into("amounts")
        | columns("id", "exact", "loose")
        | values(1, flux::decimal_t<2> { .units = 1250 }, flux::decimal_t<2> { .units = 1250 }));

    const auto row = [&](const char* column) {
        return flux::with_query(fx.db, flux::statement_t { .text = std::string("SELECT ") + column + " FROM amounts" });
    };

    CHECK(row("exact").read<std::string>() == "12.50");
    CHECK(row("exact").read<flux::decimal_t<2>>().units == 1250);

    CHECK(row("loose").read<double>() == 12.5);

    const auto refused = row("loose").try_read<flux::decimal_t<2>>();

    REQUIRE_FALSE(refused);
    CHECK(refused.error().code() == flux::EReadError::TypeMismatch);
}
