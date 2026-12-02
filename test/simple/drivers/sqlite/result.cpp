// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <chrono>
#include <string>

// ers
#include <erslib/core/type/maybe.hpp>

// fluxmt
#include <fluxmt/drivers/sqlite.hpp>

// test
#include "support/test_case.hpp"


using std::string_literals::operator ""s;


// Details ---------------------------------------------------------------------

namespace {
    namespace chr = std::chrono;

    flux::sqlite::result_t sample() {
        flux::sqlite::result_t result;

        result.columns = { "id", "name", "price", "born", "seen", "tag" };
        result.rows.push_back({
            ers::i64{ 1 }, "ann"s, ers::f64{ 2.5 }, "2020-02-03"s, "2020-02-03 04:05:06"s, flux::Value()
        });
        result.rows.push_back({
            ers::i64{ 2 }, "bob"s, ers::i64{ 7 }, flux::Value(), flux::Value(), "x"s
        });

        return result;
    }

    using traits = flux::ext::result_traits<flux::sqlite::result_t>;
}


// Shape -----------------------------------------------------------------------

FLUXMT_TEST_CASE("sqlite result traits describe the table", "[sqlite]") {
    const auto result = sample();

    STATIC_REQUIRE(flux::impl::HasResultTraits<flux::sqlite::result_t>);

    CHECK(traits::row_count(result) == 2);
    CHECK(traits::column_count(result) == 6);
    CHECK(traits::column_name(result, 0) == "id");
    CHECK(traits::column_name(result, 5) == "tag");
}

FLUXMT_TEST_CASE("sqlite result traits hand out the cell as it was read", "[sqlite]") {
    const auto result = sample();

    CHECK(*traits::cell(result, 0, 1) == flux::Value("ann"s));
    CHECK(traits::cell(result, 0, 5)->is_null());
}


// Reading ---------------------------------------------------------------------

FLUXMT_TEST_CASE("sqlite cells decode into native types", "[sqlite]") {
    const auto result = sample();

    CHECK(flux::read_cell<int>(result, 0, 0) == 1);
    CHECK(flux::read_cell<std::string>(result, 1, 1) == "bob");
    CHECK(flux::read_cell<double>(result, 0, 2) == 2.5);
    CHECK(flux::read_cell<double>(result, 1, 2) == 7.0);
    CHECK(flux::read_cell<int>(result, 1, 2) == 7);
}

FLUXMT_TEST_CASE("sqlite text cells decode into dates and timestamps", "[sqlite]") {
    const auto result = sample();

    CHECK(flux::read_cell<ers::date_t>(result, 0, 3) == ers::date_t(chr::year{ 2020 } / 2 / 3));
    CHECK(flux::read_cell<ers::timestamp_t>(result, 0, 4)
        == ers::timestamp_t(ers::date_t(chr::year{ 2020 } / 2 / 3) + chr::hours{ 4 } + chr::minutes{ 5 } + chr::seconds{ 6 }));
}

FLUXMT_TEST_CASE("sqlite NULL reads as an empty maybe", "[sqlite]") {
    const auto result = sample();

    CHECK_FALSE(flux::read_cell<ers::maybe<std::string>>(result, 0, 5));
    CHECK(flux::read_cell<ers::maybe<std::string>>(result, 1, 5) == ers::maybe<std::string>("x"));
}


// Errors ----------------------------------------------------------------------

FLUXMT_TEST_CASE("sqlite NULL into a plain type names the column", "[sqlite]") {
    const auto result = sample();
    const auto read = flux::try_read_cell<std::string>(result, 0, 5);

    REQUIRE_FALSE(read);
    CHECK(read.error().code() == flux::EReadError::NullValue);
    CHECK(read.error().to_string().contains("tag"));
}

FLUXMT_TEST_CASE("sqlite cell of another type is a mismatch", "[sqlite]") {
    const auto result = sample();

    CHECK(flux::try_read_cell<int>(result, 0, 1).error().code() == flux::EReadError::TypeMismatch);
    CHECK(flux::try_read_cell<ers::date_t>(result, 0, 1).error().code() == flux::EReadError::TypeMismatch);
}

FLUXMT_TEST_CASE("sqlite cell outside the table is reported before decoding", "[sqlite]") {
    const auto result = sample();

    CHECK(flux::try_cell(result, 2, 0).error().code() == flux::EReadError::NoRows);
    CHECK(flux::try_cell(result, 0, 6).error().code() == flux::EReadError::ColumnMissing);
    CHECK_THROWS(flux::read_cell<int>(result, 0, 6));
}
