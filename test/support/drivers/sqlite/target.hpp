#pragma once

// std
#include <chrono>
#include <limits>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

// ers
#include <erslib/core/type/general.hpp>

// fluxmt
#include <fluxmt/drivers/sqlite.hpp>

// test
#include "support/drivers/sqlite/db.hpp"


namespace test::live {
    struct sqlite_fixture {
        TempDb file;
        flux::sqlite::Database db {
            file.options(),
            flux::pool_options_t {
                .min_size        = 0,
                .max_size        = 2,
                .acquire_timeout = std::chrono::milliseconds(500)
            }
        };
    };


    struct sqlite_target {
        using Fixture = sqlite_fixture;

        static constexpr bool native_arrays = false;
        static constexpr ers::u64 wide = std::numeric_limits<ers::i64>::max();


        static flux::sqlite::Database& db(Fixture& fx) {
            return fx.db;
        }

        static std::string table(const Fixture&, std::string_view name) {
            return std::string(name);
        }

        static std::string param(size_t n) {
            return "?" + std::to_string(n);
        }

        template<typename... Args>
        static auto select_from(Args&&... args) {
            return flux::sqlite::orm::select_from(std::forward<Args>(args)...);
        }

        template<typename... Args>
        static auto insert_into(Args&&... args) {
            return flux::sqlite::orm::insert_into(std::forward<Args>(args)...);
        }

        static void run(Fixture& fx, std::string sql) {
            flux::with_query(fx.db, flux::statement_t { .text = std::move(sql) });
        }

        static void create_cells(Fixture& fx) {
            run(fx, R"(
                CREATE TABLE cells (
                    id    INTEGER PRIMARY KEY,
                    flag  INTEGER,
                    whole INTEGER,
                    wide  INTEGER,
                    ratio REAL,
                    label TEXT,
                    blob  BLOB,
                    day   TEXT,
                    stamp TEXT,
                    uid   TEXT,
                    price TEXT
                )
            )");
        }

        static void create_products(Fixture& fx) {
            run(fx, R"(
                CREATE TABLE products (
                    id    INTEGER PRIMARY KEY,
                    name  TEXT NOT NULL,
                    price REAL
                )
            )");
        }
    };
}
