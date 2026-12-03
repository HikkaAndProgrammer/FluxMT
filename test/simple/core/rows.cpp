// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <cstddef>
#include <map>
#include <string>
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
    struct product_t {
        int id;
        std::string name;
        ers::maybe<double> price;
    };

    struct renamed_t {
        [[=flux::Column<"product_id">]]
        int id;

        std::string name;

        [[=flux::Skip]]
        int cache = 7;
    };

    struct [[=flux::AllowExtra]] id_only_t {
        int id;
    };

    struct with_default_t {
        int id;

        [[=flux::AllowMissing]]
        int weight = 5;
    };

    struct base_t {
        int id;
    };

    struct derived_t : base_t {
        std::string name;
    };

    struct celsius_t {
        double degrees;
    };

    static_assert(flux::impl::column_count<product_t> == 3);
    static_assert(flux::impl::column_count<renamed_t> == 2);
    static_assert(flux::impl::column_count<derived_t> == 2);
    static_assert(flux::impl::column_name<flux::impl::column_list<renamed_t>[0]> == "product_id");
    static_assert(flux::impl::column_name<flux::impl::column_list<renamed_t>[1]> == "name");
    static_assert(flux::impl::allows_extra<id_only_t>);
    static_assert(!flux::impl::allows_extra<product_t>);


    flux::Value integer(ers::i64 number) {
        return flux::Value(number);
    }

    test::fake_result products() {
        return {
            .columns = { "id", "name", "price" },
            .rows    = {
                { integer(1), "ann"s, ers::f64{ 2.5 } },
                { integer(2), "bob"s, flux::Value() },
            }
        };
    }

    template<typename T>
    ers::Result<std::vector<T>> read_all(const test::fake_result& result) {
        auto state = flux::try_prepare_row<T>(result);

        if (!state)
            return std::move(state).extract_error();

        std::vector<T> out;

        for (size_t row = 0; row < result.rows.size(); ++row) {
            auto item = flux::try_read_row<T>(result, row, *state);

            if (!item)
                return std::move(item).extract_error();

            out.push_back(std::move(*item));
        }

        return out;
    }

    template<typename T>
    std::error_code code_of(const ers::Result<T>& result) {
        REQUIRE_FALSE(result);
        return result.error().code();
    }
}

template<>
struct flux::ext::row_reader<celsius_t> {
    struct state {};

    template<impl::HasResultTraits R>
    static ers::Result<state> prepare(const R&) {
        return state {};
    }

    template<impl::HasResultTraits R>
    static ers::Result<celsius_t> read(const R& result, size_t row, const state&) {
        auto value = impl::try_read_cell<double>(result, row, 0);

        if (!value)
            return std::move(value).extract_error();

        return celsius_t { *value - 273.15 };
    }
};


// Structs by name -------------------------------------------------------------

FLUXMT_TEST_CASE("row struct reads its members by column name", "[core]") {
    const auto rows = read_all<product_t>(products());

    REQUIRE(rows);
    REQUIRE(rows->size() == 2);

    CHECK((*rows)[0].id == 1);
    CHECK((*rows)[0].name == "ann");
    CHECK((*rows)[0].price == ers::maybe<double>(2.5));
    CHECK((*rows)[1].id == 2);
    CHECK_FALSE((*rows)[1].price);
}

FLUXMT_TEST_CASE("row struct does not depend on the order of the columns", "[core]") {
    const test::fake_result shuffled {
        .columns = { "price", "id", "name" },
        .rows    = { { ers::f64 { 2.5 }, integer(1), "ann"s } }
    };

    const auto rows = read_all<product_t>(shuffled);

    REQUIRE(rows);
    CHECK((*rows)[0].id == 1);
    CHECK((*rows)[0].name == "ann");
    CHECK((*rows)[0].price == ers::maybe<double>(2.5));
}

FLUXMT_TEST_CASE("row struct honours Column and Skip", "[core]") {
    const test::fake_result renamed {
        .columns = { "product_id", "name" },
        .rows    = { { integer(9), "ann"s } }
    };

    const auto rows = read_all<renamed_t>(renamed);

    REQUIRE(rows);
    CHECK((*rows)[0].id == 9);
    CHECK((*rows)[0].name == "ann");
    CHECK((*rows)[0].cache == 7);
}

FLUXMT_TEST_CASE("row struct reads the members of its base", "[core]") {
    const test::fake_result both {
        .columns = { "id", "name" },
        .rows    = { { integer(3), "ann"s } }
    };

    const auto rows = read_all<derived_t>(both);

    REQUIRE(rows);
    CHECK((*rows)[0].id == 3);
    CHECK((*rows)[0].name == "ann");
}


// Strict shape ----------------------------------------------------------------

FLUXMT_TEST_CASE("row struct needs a column for every member", "[core]") {
    const test::fake_result without_price {
        .columns = { "id", "name" },
        .rows    = { { integer(1), "ann"s } }
    };

    const auto rows = read_all<product_t>(without_price);

    CHECK(code_of(rows) == flux::EReadError::ColumnMissing);
    CHECK(rows.error().to_string().contains("price"));
}

FLUXMT_TEST_CASE("row struct lists every missing column at once", "[core]") {
    const test::fake_result only_id { .columns = { "id" }, .rows = {} };
    const auto rows = read_all<product_t>(only_id);

    REQUIRE_FALSE(rows);
    CHECK(rows.error().to_string().contains("name"));
    CHECK(rows.error().to_string().contains("price"));
}

FLUXMT_TEST_CASE("row struct refuses a column without a member", "[core]") {
    const test::fake_result with_weight {
        .columns = { "id", "name", "price", "weight" },
        .rows    = { { integer(1), "ann"s, ers::f64 { 2.5 }, integer(4) } }
    };

    const auto rows = read_all<product_t>(with_weight);

    CHECK(code_of(rows) == flux::EReadError::ShapeMismatch);
    CHECK(rows.error().to_string().contains("weight"));
}

FLUXMT_TEST_CASE("AllowExtra accepts columns without a member", "[core]") {
    const auto rows = read_all<id_only_t>(products());

    REQUIRE(rows);
    CHECK((*rows)[1].id == 2);
}

FLUXMT_TEST_CASE("row struct refuses a column that appears twice", "[core]") {
    const test::fake_result twice {
        .columns = { "id", "name", "price", "id" },
        .rows    = {}
    };

    const auto rows = read_all<product_t>(twice);

    CHECK(code_of(rows) == flux::EReadError::ShapeMismatch);
    CHECK(rows.error().to_string().contains("twice"));
}

FLUXMT_TEST_CASE("AllowMissing keeps the default of a missing column", "[core]") {
    const test::fake_result only_id { .columns = { "id" }, .rows = { { integer(1) } } };
    const auto without = read_all<with_default_t>(only_id);

    REQUIRE(without);
    CHECK((*without)[0].id == 1);
    CHECK((*without)[0].weight == 5);

    const test::fake_result both { .columns = { "id", "weight" }, .rows = { { integer(1), integer(8) } } };
    const auto with = read_all<with_default_t>(both);

    REQUIRE(with);
    CHECK((*with)[0].weight == 8);
}

FLUXMT_TEST_CASE("a maybe member does not excuse a missing column", "[core]") {
    const test::fake_result without_price { .columns = { "id", "name" }, .rows = {} };

    CHECK(code_of(read_all<product_t>(without_price)) == flux::EReadError::ColumnMissing);
}

FLUXMT_TEST_CASE("the shape is checked even when there are no rows", "[core]") {
    const test::fake_result empty { .columns = { "id" }, .rows = {} };

    CHECK(code_of(read_all<product_t>(empty)) == flux::EReadError::ColumnMissing);
    CHECK(read_all<id_only_t>(empty)->empty());
}


// Cells -----------------------------------------------------------------------

FLUXMT_TEST_CASE("row error names the row and the column", "[core]") {
    const test::fake_result broken {
        .columns = { "id", "name", "price" },
        .rows    = {
            { integer(1), "ann"s, flux::Value() },
            { integer(2), flux::Value(), flux::Value() },
        }
    };

    const auto rows = read_all<product_t>(broken);

    CHECK(code_of(rows) == flux::EReadError::NullValue);
    CHECK(rows.error().to_string().contains("row 1"));
    CHECK(rows.error().to_string().contains("name"));
}

FLUXMT_TEST_CASE("row cell of another type is a mismatch", "[core]") {
    const test::fake_result wrong {
        .columns = { "id", "name", "price" },
        .rows    = { { "x"s, "ann"s, flux::Value() } }
    };

    CHECK(code_of(read_all<product_t>(wrong)) == flux::EReadError::TypeMismatch);
}

FLUXMT_TEST_CASE("row out of range is NoRows", "[core]") {
    const auto result = products();
    const auto state = flux::try_prepare_row<product_t>(result);

    REQUIRE(state);
    CHECK(code_of(flux::try_read_row<product_t>(result, 2, *state)) == flux::EReadError::NoRows);
}


// Scalars ---------------------------------------------------------------------

FLUXMT_TEST_CASE("scalar row reads its only column", "[core]") {
    const test::fake_result numbers { .columns = { "n" }, .rows = { { integer(4) }, { integer(5) } } };
    const auto rows = read_all<int>(numbers);

    REQUIRE(rows);
    CHECK(*rows == std::vector<int>{ 4, 5 });

    const auto texts = read_all<ers::maybe<std::string>>(test::fake_result { .columns = { "s" }, .rows = { { flux::Value() }, { "x"s } } });

    REQUIRE(texts);
    CHECK_FALSE((*texts)[0]);
    CHECK((*texts)[1] == ers::maybe<std::string>("x"));
}

FLUXMT_TEST_CASE("scalar row needs exactly one column", "[core]") {
    const test::fake_result two { .columns = { "a", "b" }, .rows = { { integer(1), integer(2) } } };

    CHECK(code_of(read_all<int>(two)) == flux::EReadError::ShapeMismatch);
    CHECK(code_of(read_all<int>(test::fake_result { {}, {} })) == flux::EReadError::ShapeMismatch);
}

FLUXMT_TEST_CASE("scalar row error names the column", "[core]") {
    const test::fake_result nulls { .columns = { "n" }, .rows = { { flux::Value() } } };
    const auto rows = read_all<int>(nulls);

    CHECK(code_of(rows) == flux::EReadError::NullValue);
    CHECK(rows.error().to_string().contains("column 'n'"));
}


// Positional ------------------------------------------------------------------

FLUXMT_TEST_CASE("tuple and pair read by position", "[core]") {
    const auto tuples = read_all<std::tuple<int, std::string, ers::maybe<double>>>(products());

    REQUIRE(tuples);
    CHECK(std::get<0>((*tuples)[0]) == 1);
    CHECK(std::get<1>((*tuples)[0]) == "ann");
    CHECK(std::get<2>((*tuples)[0]) == ers::maybe<double>(2.5));
    CHECK_FALSE(std::get<2>((*tuples)[1]));

    const test::fake_result two { .columns = { "k", "v" }, .rows = { { "a"s, integer(1) } } };
    const auto pairs = read_all<std::pair<std::string, int>>(two);

    REQUIRE(pairs);
    CHECK((*pairs)[0] == std::pair<std::string, int>{ "a", 1 });
}

FLUXMT_TEST_CASE("tuple needs as many columns as it has elements", "[core]") {
    CHECK(code_of(read_all<std::tuple<int, std::string>>(products())) == flux::EReadError::ShapeMismatch);
    CHECK(code_of(read_all<std::pair<int, int>>(products())) == flux::EReadError::ShapeMismatch);
}

FLUXMT_TEST_CASE("tuple error names the column", "[core]") {
    const test::fake_result wrong { .columns = { "a", "b" }, .rows = { { integer(1), "x"s } } };
    const auto rows = read_all<std::tuple<int, int>>(wrong);

    CHECK(code_of(rows) == flux::EReadError::TypeMismatch);
    CHECK(rows.error().to_string().contains("column 'b'"));
}


// Dynamic and custom ----------------------------------------------------------

FLUXMT_TEST_CASE("dynamic row keeps every cell as it is", "[core]") {
    const auto rows = read_all<std::vector<flux::Value>>(products());

    REQUIRE(rows);
    CHECK((*rows)[0] == std::vector<flux::Value>{ integer(1), "ann"s, ers::f64{ 2.5 } });
    CHECK((*rows)[1][2].is_null());
}

FLUXMT_TEST_CASE("a custom row reader wins over the aggregate one", "[core]") {
    const test::fake_result kelvin { .columns = { "k" }, .rows = { { ers::f64 { 300.0 } } } };
    const auto rows = read_all<celsius_t>(kelvin);

    REQUIRE(rows);
    CHECK((*rows)[0].degrees == 300.0 - 273.15);
}


// String maps -----------------------------------------------------------------

FLUXMT_TEST_CASE("string map row reads every column by name", "[core]") {
    const test::fake_result hash { .columns = { "a", "b" }, .rows = { { integer(1), integer(2) } } };

    const auto rows = read_all<std::map<std::string, int>>(hash);

    REQUIRE(rows);
    CHECK((*rows)[0] == std::map<std::string, int>{ { "a", 1 }, { "b", 2 } });

    const auto fast = read_all<ers::StringMap<int>>(hash);

    REQUIRE(fast);
    CHECK((*fast)[0].size() == 2);
    CHECK((*fast)[0].at("b") == 2);
}

FLUXMT_TEST_CASE("string map row names a bad cell and refuses a duplicate column", "[core]") {
    const test::fake_result wrong { .columns = { "a", "b" }, .rows = { { integer(1), "x"s } } };
    const auto rows = read_all<std::map<std::string, int>>(wrong);

    CHECK(code_of(rows) == flux::EReadError::TypeMismatch);
    CHECK(rows.error().to_string().contains("column 'b'"));

    const test::fake_result twice { .columns = { "a", "a" }, .rows = { { integer(1), integer(2) } } };

    CHECK(code_of(read_all<std::map<std::string, int>>(twice)) == flux::EReadError::ShapeMismatch);
}
