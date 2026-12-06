#pragma once

// std
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

// ers
#include <erslib/core/type/general.hpp>

// fluxmt
#include <fluxmt/drivers/psql.hpp>

// test
#include "support/drivers/psql/live.hpp"


namespace test::live {
    struct psql_target {
        using Fixture = Sandbox;

        static constexpr bool native_arrays = true;
        static constexpr ers::u64 wide = (ers::u64 { 1 } << 63) + 5;


        static flux::psql::Database& db(Fixture& fx) {
            return fx.db();
        }

        static std::string table(const Fixture& fx, std::string_view name) {
            return fx.schema() + "." + std::string(name);
        }

        static std::string param(size_t n) {
            return "$" + std::to_string(n);
        }

        template<typename... Args>
        static auto select_from(Args&&... args) {
            return flux::psql::orm::select_from(std::forward<Args>(args)...);
        }

        template<typename... Args>
        static auto insert_into(Args&&... args) {
            return flux::psql::orm::insert_into(std::forward<Args>(args)...);
        }

        static void run(Fixture& fx, std::string sql) {
            flux::with_query(fx.db(), flux::statement_t { .text = std::move(sql) });
        }

        static void create_cells(Fixture& fx) {
            run(fx, fx.sql(R"(
                CREATE TABLE @.cells (
                    id    integer          PRIMARY KEY,
                    flag  boolean,
                    whole bigint,
                    wide  numeric(20, 0),
                    ratio double precision,
                    label text,
                    blob  bytea,
                    day   date,
                    stamp timestamptz,
                    uid   uuid,
                    price numeric(18, 2)
                )
            )"));
        }

        static void create_products(Fixture& fx) {
            run(fx, fx.sql(R"(
                CREATE TABLE @.products (
                    id    integer          PRIMARY KEY,
                    name  text             NOT NULL,
                    price double precision
                )
            )"));
        }
    };
}
