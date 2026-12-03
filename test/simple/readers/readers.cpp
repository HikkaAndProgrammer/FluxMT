// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <deque>
#include <set>
#include <string>
#include <system_error>
#include <tuple>
#include <vector>

// ers
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core.hpp>
#include <fluxmt/readers.hpp>

// test
#include "support/fake_result.hpp"
#include "support/test_case.hpp"


using std::string_literals::operator ""s;


// Details ---------------------------------------------------------------------

namespace {
    struct product_t {
        int id;
        std::string name;
    };

    flux::Value integer(ers::i64 number) {
        return flux::Value(number);
    }

    test::fake_result empty() {
        return { .columns = { "id", "name" }, .rows = {} };
    }

    test::fake_result single() {
        return { .columns = { "id", "name" }, .rows = { { integer(1), "ann"s } } };
    }

    test::fake_result pair_of_rows() {
        return { .columns = { "id", "name" }, .rows = { { integer(1), "ann"s }, { integer(2), "bob"s } } };
    }

    test::fake_result wrong_shape() {
        return { .columns = { "id" }, .rows = { { integer(1) } } };
    }

    test::fake_result broken_second_row() {
        return { .columns = { "id", "name" }, .rows = { { integer(1), "ann"s }, { flux::Value(), "bob"s } } };
    }

    template<typename T>
    std::error_code code_of(const ers::Result<T>& result) {
        REQUIRE_FALSE(result);
        return result.error().code();
    }
}


// read_one --------------------------------------------------------------------

FLUXMT_TEST_CASE("read_one returns the only row", "[readers]") {
    const auto item = flux::read_one<product_t>(single());

    CHECK(item.id == 1);
    CHECK(item.name == "ann");

    const auto tuple = flux::try_read_one<std::tuple<int, std::string>>(single());

    REQUIRE(tuple);
    CHECK(std::get<0>(*tuple) == 1);
}

FLUXMT_TEST_CASE("read_one reports no rows and too many rows", "[readers]") {
    CHECK(code_of(flux::try_read_one<product_t>(empty())) == flux::EReadError::NoRows);
    CHECK(code_of(flux::try_read_one<product_t>(pair_of_rows())) == flux::EReadError::TooManyRows);

    CHECK_THROWS(flux::read_one<product_t>(empty()));
    CHECK_THROWS(flux::read_one<product_t>(pair_of_rows()));
}

FLUXMT_TEST_CASE("read_one reports a shape error before it looks at the rows", "[readers]") {
    CHECK(code_of(flux::try_read_one<product_t>(wrong_shape())) == flux::EReadError::ColumnMissing);

    const test::fake_result no_rows { .columns = { "id" }, .rows = {} };
    CHECK(code_of(flux::try_read_one<product_t>(no_rows)) == flux::EReadError::ColumnMissing);
}

FLUXMT_TEST_CASE("read_one reads a scalar", "[readers]") {
    const test::fake_result count { .columns = { "count" }, .rows = { { integer(42) } } };

    CHECK(flux::read_one<int>(count) == 42);
    CHECK(flux::read_one<ers::maybe<int>>(count) == ers::maybe<int>(42));
}


// read_optional ---------------------------------------------------------------

FLUXMT_TEST_CASE("read_optional returns none, or the only row", "[readers]") {
    CHECK_FALSE(flux::read_optional<product_t>(empty()));

    const auto item = flux::read_optional<product_t>(single());

    REQUIRE(item);
    CHECK(item->name == "ann");
}

FLUXMT_TEST_CASE("read_optional reports too many rows and shape errors", "[readers]") {
    CHECK(code_of(flux::try_read_optional<product_t>(pair_of_rows())) == flux::EReadError::TooManyRows);
    CHECK(code_of(flux::try_read_optional<product_t>(wrong_shape())) == flux::EReadError::ColumnMissing);

    CHECK_THROWS(flux::read_optional<product_t>(pair_of_rows()));
}

FLUXMT_TEST_CASE("read_optional does not confuse no row with a NULL cell", "[readers]") {
    const test::fake_result null_cell { .columns = { "n" }, .rows = { { flux::Value() } } };

    const auto item = flux::read_optional<ers::maybe<int>>(null_cell);

    REQUIRE(item);
    CHECK_FALSE(*item);
}


// read_all --------------------------------------------------------------------

FLUXMT_TEST_CASE("read_all fills a container", "[readers]") {
    const auto items = flux::read_all<std::vector<product_t>>(pair_of_rows());

    REQUIRE(items.size() == 2);
    CHECK(items[0].name == "ann");
    CHECK(items[1].id == 2);

    CHECK(flux::read_all<std::vector<product_t>>(empty()).empty());
}

FLUXMT_TEST_CASE("read_all works with other containers and element shapes", "[readers]") {
    const auto queue = flux::read_all<std::deque<product_t>>(pair_of_rows());
    CHECK(queue.size() == 2);

    const test::fake_result ids { .columns = { "id" }, .rows = { { integer(3) }, { integer(1) }, { integer(3) } } };

    const auto unique = flux::read_all<std::set<int>>(ids);
    CHECK(unique == std::set<int> { 1, 3 });

    const auto nullable = flux::read_all<std::vector<ers::maybe<int>>>(
        test::fake_result { .columns = { "n" }, .rows = { { integer(1) }, { flux::Value() } } });

    REQUIRE(nullable.size() == 2);
    CHECK(nullable[0] == ers::maybe<int>(1));
    CHECK_FALSE(nullable[1]);

    const auto rows = flux::read_all<std::vector<std::vector<flux::Value>>>(pair_of_rows());
    CHECK(rows.size() == 2);
}

FLUXMT_TEST_CASE("read_all names the row that failed", "[readers]") {
    const auto items = flux::try_read_all<std::vector<product_t>>(broken_second_row());

    REQUIRE_FALSE(items);
    CHECK(items.error().code() == flux::EReadError::NullValue);
    CHECK(items.error().to_string().contains("row 1"));

    CHECK(code_of(flux::try_read_all<std::vector<product_t>>(wrong_shape())) == flux::EReadError::ColumnMissing);
    CHECK_THROWS(flux::read_all<std::vector<product_t>>(broken_second_row()));
}


// read_view -------------------------------------------------------------------

FLUXMT_TEST_CASE("read_view reads rows lazily", "[readers]") {
    const auto result = pair_of_rows();
    auto view = flux::read_view<product_t>(result);

    CHECK(view.size() == 2);

    std::vector<std::string> names;

    for (const auto& item : view)
        names.push_back(item.name);

    CHECK(names == std::vector<std::string> { "ann", "bob" });
}

FLUXMT_TEST_CASE("read_view throws from the broken row only", "[readers]") {
    const auto result = broken_second_row();
    auto view = flux::read_view<product_t>(result);

    auto it = view.begin();

    CHECK((*it).id == 1);
    CHECK_THROWS(*++it);
}

FLUXMT_TEST_CASE("try_read_view yields a Result per row", "[readers]") {
    const auto result = broken_second_row();
    auto view = flux::try_read_view<product_t>(result);

    REQUIRE(view);

    auto it = view->begin();

    CHECK(static_cast<bool>(*it));
    CHECK(code_of(*++it) == flux::EReadError::NullValue);
}

FLUXMT_TEST_CASE("read_view reports a shape error up front", "[readers]") {
    const auto result = wrong_shape();

    CHECK(code_of(flux::try_read_view<product_t>(result)) == flux::EReadError::ColumnMissing);
    CHECK_THROWS(flux::read_view<product_t>(result));
}
