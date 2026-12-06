#pragma once

// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <chrono>
#include <cstdint>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

// ers
#include <erslib/core/type/general.hpp>
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/time.hpp>
#include <erslib/core/type/uuid.hpp>

// fluxmt
#include <fluxmt/core.hpp>
#include <fluxmt/core/scaled.hpp>
#include <fluxmt/executors.hpp>
#include <fluxmt/sql.hpp>


using std::string_literals::operator ""s;


// Types -----------------------------------------------------------------------

namespace test::live::read {
    struct cells_t {
        int id;
        bool flag;
        ers::i64 whole;
        ers::u64 wide;
        double ratio;
        std::string label;
        flux::value_bytes_t blob;
        ers::date_t day;
        ers::timestamp_t stamp;
        ers::uuid uid;
        flux::decimal_t<2> price;
    };

    struct nulls_t {
        ers::maybe<int> id;
        ers::maybe<bool> flag;
        ers::maybe<ers::i64> whole;
        ers::maybe<ers::u64> wide;
        ers::maybe<double> ratio;
        ers::maybe<std::string> label;
        ers::maybe<flux::value_bytes_t> blob;
        ers::maybe<ers::date_t> day;
        ers::maybe<ers::timestamp_t> stamp;
        ers::maybe<ers::uuid> uid;
        ers::maybe<flux::decimal_t<2>> price;
    };

    struct product_t {
        int id;
        std::string name;
        ers::maybe<double> price;
    };

    struct strict_product_t {
        int id;
        std::string name;
        double price;
    };
}


// Details ---------------------------------------------------------------------

namespace test::live::read {
    template<typename Target>
    void seed_products(typename Target::Fixture& fx) {
        using namespace flux::orm;

        Target::create_products(fx);

        const auto products = Target::table(fx, "products");

        flux::with_query(Target::db(fx), Target::insert_into(products)
            | columns("id", "name", "price")
            | values(1, "pen"s, 1.5));

        flux::with_query(Target::db(fx), Target::insert_into(products)
            | columns("id", "name", "price")
            | values(2, "ink"s, flux::Value {}));

        flux::with_query(Target::db(fx), Target::insert_into(products)
            | columns("id", "name", "price")
            | values(3, "pad"s, 3.25));
    }

    template<typename Target>
    auto all_products(typename Target::Fixture& fx) {
        using namespace flux::orm;

        return flux::with_query(Target::db(fx), Target::select_from(Target::table(fx, "products")) | order_by("id"));
    }

    template<typename Target>
    auto product_by_id(typename Target::Fixture& fx, int id) {
        using namespace flux::orm;

        return flux::with_query(Target::db(fx), Target::select_from(Target::table(fx, "products")) | where(col("id") == id));
    }

    template<typename Target>
    auto raw(typename Target::Fixture& fx, std::string sql) {
        return flux::with_query(Target::db(fx), flux::statement_t { .text = std::move(sql) });
    }
}


// Round trip ------------------------------------------------------------------

namespace test::live::read {
    template<typename Target>
    void check_roundtrip() {
        using namespace flux::orm;
        namespace chr = std::chrono;

        typename Target::Fixture fx;
        Target::create_cells(fx);

        const auto cells = Target::table(fx, "cells");

        const auto day = ers::date_t(chr::year { 2026 } / 11 / 24);
        const ers::timestamp_t stamp = day + chr::hours { 12 } + chr::minutes { 30 } + chr::seconds { 5 } + chr::microseconds { 123456 };
        const auto uid = ers::to_uuid("123e4567-e89b-12d3-a456-426614174000");
        const flux::value_bytes_t blob { std::byte { 0 }, std::byte { 1 }, std::byte { 0xff } };
        const auto label = "café ✓ 'quoted'"s;

        flux::with_query(Target::db(fx), Target::insert_into(cells)
            | columns("id", "flag", "whole", "wide", "ratio", "label", "blob", "day", "stamp", "uid", "price")
            | values(1, true, ers::i64 { -7 }, Target::wide, 2.5, label, blob, day, stamp, uid, flux::decimal_t<2> { .units = 1250 }));

        flux::with_query(Target::db(fx), Target::insert_into(cells)
            | columns("id", "flag", "whole", "wide", "ratio", "label", "blob", "day", "stamp", "uid", "price")
            | values(2, flux::Value {}, flux::Value {}, flux::Value {}, flux::Value {}, flux::Value {},
                flux::Value {}, flux::Value {}, flux::Value {}, flux::Value {}, flux::Value {}));

        const auto first = flux::with_query(Target::db(fx), Target::select_from(cells) | where(col("id") == 1))
            .template read<cells_t>();

        CHECK(first.id == 1);
        CHECK(first.flag);
        CHECK(first.whole == -7);
        CHECK(first.wide == Target::wide);
        CHECK(first.ratio == 2.5);
        CHECK(first.label == label);
        CHECK(first.blob == blob);
        CHECK(first.day == day);
        CHECK(first.stamp == stamp);
        CHECK(first.uid == uid);
        CHECK(first.price.units == 1250);

        const auto second = flux::with_query(Target::db(fx), Target::select_from(cells) | where(col("id") == 2))
            .template read<nulls_t>();

        REQUIRE(second.id);
        CHECK(*second.id == 2);
        CHECK_FALSE(second.flag);
        CHECK_FALSE(second.whole);
        CHECK_FALSE(second.wide);
        CHECK_FALSE(second.ratio);
        CHECK_FALSE(second.label);
        CHECK_FALSE(second.blob);
        CHECK_FALSE(second.day);
        CHECK_FALSE(second.stamp);
        CHECK_FALSE(second.uid);
        CHECK_FALSE(second.price);
    }

    template<typename Target>
    void check_refusals() {
        typename Target::Fixture fx;

        const auto echo = "SELECT " + Target::param(1);

        CHECK_THROWS_AS(
            flux::with_query(Target::db(fx), flux::statement_t { .text = echo, .params = { flux::Value(flux::value_map_t {}) } }),
            std::invalid_argument);

        if constexpr (!Target::native_arrays) {
            CHECK_THROWS_AS(
                flux::with_query(Target::db(fx), flux::statement_t { .text = echo, .params = { flux::Value(flux::value_array_t { 1, 2 }) } }),
                std::invalid_argument);
        }
    }
}


// Shapes ----------------------------------------------------------------------

namespace test::live::read {
    template<typename Target>
    void check_shapes() {
        typename Target::Fixture fx;
        seed_products<Target>(fx);

        const auto products = Target::table(fx, "products");

        const auto rows = all_products<Target>(fx).template read<std::vector<product_t>>();

        REQUIRE(rows.size() == 3);
        CHECK(rows[0].id == 1);
        CHECK(rows[0].name == "pen");
        REQUIRE(rows[0].price);
        CHECK(*rows[0].price == 1.5);
        CHECK(rows[1].name == "ink");
        CHECK_FALSE(rows[1].price);
        REQUIRE(rows[2].price);
        CHECK(*rows[2].price == 3.25);

        CHECK(raw<Target>(fx, "SELECT count(*) FROM " + products).template read<int>() == 3);

        CHECK(raw<Target>(fx, "SELECT id, name FROM " + products + " WHERE id = 1").template read<std::tuple<int, std::string>>()
            == std::tuple<int, std::string> { 1, "pen" });

        CHECK(raw<Target>(fx, "SELECT id FROM " + products + " ORDER BY id").template read<std::vector<int>>()
            == std::vector<int> { 1, 2, 3 });

        CHECK(raw<Target>(fx, "SELECT id FROM " + products).template read<std::set<int>>()
            == std::set<int> { 1, 2, 3 });

        const auto found = product_by_id<Target>(fx, 3).template read<ers::maybe<product_t>>();

        REQUIRE(found);
        CHECK(found->name == "pad");

        CHECK_FALSE(product_by_id<Target>(fx, 99).template read<ers::maybe<product_t>>());

        const auto null_cell = raw<Target>(fx, "SELECT price FROM " + products + " WHERE id = 2");
        const auto set_cell = raw<Target>(fx, "SELECT price FROM " + products + " WHERE id = 1");
        const auto no_row = raw<Target>(fx, "SELECT price FROM " + products + " WHERE id = 99");

        CHECK_FALSE(null_cell.template one<ers::maybe<double>>());
        CHECK(set_cell.template one<ers::maybe<double>>() == ers::maybe<double>(1.5));
        CHECK_FALSE(no_row.template read<ers::maybe<double>>());
        CHECK(set_cell.template read<ers::maybe<double>>() == ers::maybe<double>(1.5));
        CHECK(null_cell.template try_read<ers::maybe<double>>().error().code() == flux::EReadError::NullValue);
    }

    template<typename Target>
    void check_views() {
        typename Target::Fixture fx;
        seed_products<Target>(fx);

        const auto result = all_products<Target>(fx);

        const auto borrowed = result.template view<product_t>();

        REQUIRE(borrowed.size() == 3);
        CHECK(borrowed[0].name == "pen");
        CHECK(borrowed[2].name == "pad");

        std::vector<int> ids;
        for (const auto& item : borrowed)
            ids.push_back(item.id);

        CHECK(ids == std::vector<int> { 1, 2, 3 });

        const auto owning = all_products<Target>(fx).template view<product_t>();

        REQUIRE(owning.size() == 3);
        CHECK(owning[1].name == "ink");
        CHECK_FALSE(owning[1].price);

        const auto checked = result.template try_view<product_t>();

        REQUIRE(checked);
        REQUIRE(checked->size() == 3);

        const auto item = (*checked)[0];

        REQUIRE(item);
        CHECK(item->name == "pen");

        const auto wrong = result.template try_view<strict_product_t>();

        REQUIRE(wrong);

        const auto bad = (*wrong)[1];

        REQUIRE_FALSE(bad);
        CHECK(bad.error().code() == flux::EReadError::NullValue);
    }
}


// Errors ----------------------------------------------------------------------

namespace test::live::read {
    template<typename Target>
    void check_errors() {
        typename Target::Fixture fx;
        seed_products<Target>(fx);

        const auto products = Target::table(fx, "products");

        const auto none = product_by_id<Target>(fx, 99).template try_read<product_t>();

        REQUIRE_FALSE(none);
        CHECK(none.error().code() == flux::EReadError::NoRows);

        const auto many = all_products<Target>(fx).template try_read<product_t>();

        REQUIRE_FALSE(many);
        CHECK(many.error().code() == flux::EReadError::TooManyRows);

        const auto missing = raw<Target>(fx, "SELECT id, name FROM " + products).template try_read<std::vector<product_t>>();

        REQUIRE_FALSE(missing);
        CHECK(missing.error().code() == flux::EReadError::ColumnMissing);
        CHECK(missing.error().to_string().contains("price"));

        const auto missing_empty = raw<Target>(fx, "SELECT id, name FROM " + products + " WHERE id = 99")
            .template try_read<product_t>();

        REQUIRE_FALSE(missing_empty);
        CHECK(missing_empty.error().code() == flux::EReadError::ColumnMissing);
        CHECK(missing_empty.error().to_string().contains("price"));

        const auto null = product_by_id<Target>(fx, 2).template try_read<strict_product_t>();

        REQUIRE_FALSE(null);
        CHECK(null.error().code() == flux::EReadError::NullValue);
        CHECK(null.error().to_string().contains("price"));

        const auto range = raw<Target>(fx, "SELECT 70000").template try_read<std::int16_t>();

        REQUIRE_FALSE(range);
        CHECK(range.error().code() == flux::EReadError::OutOfRange);

        const auto text = raw<Target>(fx, "SELECT 'abc'").template try_read<int>();

        REQUIRE_FALSE(text);
        CHECK(text.error().code() == flux::EReadError::TypeMismatch);

        const auto extra = raw<Target>(fx, "SELECT id, name, price, id AS extra FROM " + products + " WHERE id = 1")
            .template try_read<product_t>();

        REQUIRE_FALSE(extra);
        CHECK(extra.error().code() == flux::EReadError::ShapeMismatch);
        CHECK(extra.error().to_string().contains("extra"));

        const auto wide = raw<Target>(fx, "SELECT 1, 2").template try_read<int>();

        REQUIRE_FALSE(wide);
        CHECK(wide.error().code() == flux::EReadError::ShapeMismatch);
    }
}
