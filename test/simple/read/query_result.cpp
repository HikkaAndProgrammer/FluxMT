// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <map>
#include <set>
#include <string>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

// ers
#include <erslib/core/fwd.hpp>
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core.hpp>

// test
#include "support/fake_result.hpp"
#include "support/test_case.hpp"


using std::string_literals::operator ""s;


// Details ---------------------------------------------------------------------

namespace {
    using result_type = flux::QueryResult<test::fake_result>;

    struct product_t {
        int id;
        std::string name;
    };

    flux::Value integer(ers::i64 number) {
        return flux::Value(number);
    }

    result_type make(std::vector<std::vector<flux::Value>> rows) {
        return result_type(test::fake_result { .columns = { "id", "name" }, .rows = std::move(rows) });
    }

    result_type none() {
        return make({});
    }

    result_type single() {
        return make({ { integer(1), "ann"s } });
    }

    result_type pair() {
        return make({ { integer(1), "ann"s }, { integer(2), "bob"s } });
    }

    template<typename T>
    std::error_code code_of(const ers::Result<T>& result) {
        REQUIRE_FALSE(result);
        return result.error().code();
    }

    static_assert(flux::impl::HasResultTraits<result_type>);
}


// Shape from the type ---------------------------------------------------------

FLUXMT_TEST_CASE("QueryResult read of a row type is exactly one row", "[core]") {
    const auto item = single().read<product_t>();

    CHECK(item.id == 1);
    CHECK(item.name == "ann");

    CHECK(code_of(none().try_read<product_t>()) == flux::EReadError::NoRows);
    CHECK(code_of(pair().try_read<product_t>()) == flux::EReadError::TooManyRows);
    CHECK_THROWS(pair().read<product_t>());
}

FLUXMT_TEST_CASE("QueryResult read of maybe is zero or one row", "[core]") {
    CHECK_FALSE(none().read<ers::maybe<product_t>>());

    const auto item = single().read<ers::maybe<product_t>>();

    REQUIRE(item);
    CHECK(item->name == "ann");

    CHECK(code_of(pair().try_read<ers::maybe<product_t>>()) == flux::EReadError::TooManyRows);
}

FLUXMT_TEST_CASE("QueryResult read of a container is every row", "[core]") {
    const auto items = pair().read<std::vector<product_t>>();

    REQUIRE(items.size() == 2);
    CHECK(items[1].name == "bob");

    CHECK(none().read<std::vector<product_t>>().empty());

    const auto ids = pair().read<std::set<std::tuple<int, std::string>>>();
    CHECK(ids.size() == 2);
}

FLUXMT_TEST_CASE("QueryResult read of a scalar reads one cell", "[core]") {
    const result_type count(test::fake_result { .columns = { "count" }, .rows = { { integer(42) } } });

    CHECK(count.read<int>() == 42);
    CHECK(count.one<ers::maybe<int>>() == ers::maybe<int>(42));
    CHECK(count.read<std::vector<int>>() == std::vector<int> { 42 });
}

FLUXMT_TEST_CASE("QueryResult read of a string map is one row", "[core]") {
    const result_type hash(test::fake_result { .columns = { "a", "b" }, .rows = { { integer(1), integer(2) } } });

    CHECK(hash.read<std::map<std::string, int>>() == std::map<std::string, int> { { "a", 1 }, { "b", 2 } });
    CHECK(hash.read<ers::StringMap<int>>().size() == 2);
    CHECK(hash.all<std::vector<std::map<std::string, int>>>().size() == 1);
}

FLUXMT_TEST_CASE("QueryResult spells the shapes out", "[core]") {
    const auto result = pair();

    CHECK(result.row_count() == 2);
    CHECK_FALSE(result.empty());
    CHECK(none().empty());

    CHECK(result.all<std::vector<product_t>>().size() == 2);
    CHECK_FALSE(none().maybe<product_t>());
    CHECK(code_of(result.try_one<product_t>()) == flux::EReadError::TooManyRows);
    CHECK(code_of(result.try_maybe<product_t>()) == flux::EReadError::TooManyRows);

    const auto all = result.try_all<std::vector<product_t>>();
    REQUIRE(all);
    CHECK(all->size() == 2);
}

FLUXMT_TEST_CASE("QueryResult is a result for the free readers", "[core]") {
    const auto result = pair();

    CHECK(flux::read_all<std::vector<product_t>>(result).size() == 2);
    CHECK(flux::read_view<product_t>(result).size() == 2);
}


// Views -----------------------------------------------------------------------

FLUXMT_TEST_CASE("QueryResult view borrows from an lvalue", "[core]") {
    const auto result = pair();

    std::vector<std::string> names;

    for (const auto& item : result.view<product_t>())
        names.push_back(item.name);

    CHECK(names == std::vector<std::string> { "ann", "bob" });
}

FLUXMT_TEST_CASE("QueryResult view of a temporary owns the result", "[core]") {
    auto view = pair().view<product_t>();

    REQUIRE(view.size() == 2);

    std::vector<int> ids;

    for (const auto& item : view)
        ids.push_back(item.id);

    CHECK(ids == std::vector<int> { 1, 2 });
}

FLUXMT_TEST_CASE("QueryResult try_view of a temporary yields a Result per row", "[core]") {
    auto view = make({ { integer(1), "ann"s }, { flux::Value(), "bob"s } }).try_view<product_t>();

    REQUIRE(view);

    auto it = view->begin();

    CHECK(static_cast<bool>(*it));
    CHECK(code_of(*++it) == flux::EReadError::NullValue);
}

FLUXMT_TEST_CASE("QueryResult view reports a shape error up front", "[core]") {
    const result_type wrong(test::fake_result { .columns = { "id" }, .rows = { { integer(1) } } });

    CHECK(code_of(wrong.try_view<product_t>()) == flux::EReadError::ColumnMissing);
    CHECK_THROWS(wrong.view<product_t>());
    CHECK_THROWS(result_type(test::fake_result { .columns = { "id" }, .rows = {} }).view<product_t>());
}
