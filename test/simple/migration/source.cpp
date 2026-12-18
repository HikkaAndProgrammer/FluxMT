// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// ers
#include <erslib/core/hashing/fnv.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/migration/error_code.hpp>
#include <fluxmt/migration/source.hpp>

// test
#include "support/temp_dir.hpp"
#include "support/test_case.hpp"


using flux::impl::EApplyOn;
using flux::impl::load_migrations;
using flux::impl::migration_t;
using flux::impl::parse_migration;


// Details ---------------------------------------------------------------------

namespace {
    migration_t parsed(std::string_view filename, std::string sql = "SELECT 1;") {
        auto result = parse_migration(filename, std::move(sql));
        REQUIRE(result);
        return std::move(*result);
    }

    bool rejected(std::string_view filename, std::string sql = "SELECT 1;") {
        return !parse_migration(filename, std::move(sql));
    }

    flux::EMigrationError error_of(std::string_view filename, std::string sql = "SELECT 1;") {
        auto result = parse_migration(filename, std::move(sql));
        REQUIRE_FALSE(result);
        return ers::code_to_enum<flux::EMigrationError>(result.error().code());
    }

    std::string claim(std::string_view table, std::string_view text) {
        return std::format("-- flux: table {} {:016x}\n", table, ers::Fnv1AHash<std::string_view> {}(text));
    }
}


// Checksum --------------------------------------------------------------------

FLUXMT_TEST_CASE("migration checksum ignores line endings", "[migration]") {
    CHECK(parsed("0001_x.always.sql", "SELECT 1;\r\nSELECT 2;").checksum
        == parsed("0001_x.always.sql", "SELECT 1;\nSELECT 2;").checksum);
}

FLUXMT_TEST_CASE("migration checksum is canonical", "[migration]") {
    const auto base = parsed("0001_x.always.sql", "SELECT a, b FROM t;");

    CHECK(parsed("0001_x.always.sql", "select a,b\n  from t ;\n\n").checksum == base.checksum);
    CHECK(parsed("0001_x.always.sql", "-- why\nSELECT a, b FROM t; /* ok */").checksum == base.checksum);
    CHECK(parsed("0001_x.always.sql", "SELECT a, c FROM t;").checksum != base.checksum);
    CHECK(parsed("0001_x.always.sql", "SELECT a, b FROM t").checksum != base.checksum);
}

FLUXMT_TEST_CASE("migration checksum counts directives", "[migration]") {
    const auto a = parsed("0001_x.existing.sql", claim("public.sales", "x") + "SELECT 1;");
    const auto b = parsed("0001_x.existing.sql", claim("public.sales", "y") + "SELECT 1;");
    const auto c = parsed("0001_x.existing.sql", claim("public.sales", "x") + "\n\n-- note\nSELECT   1;");

    CHECK(a.checksum != b.checksum);
    CHECK(a.checksum == c.checksum);
}


// File names ------------------------------------------------------------------

FLUXMT_TEST_CASE("migration file names", "[migration]") {
    const auto existing = parsed("0001_products_add_sku.existing.sql");

    CHECK(existing.id == "0001_products_add_sku");
    CHECK(existing.version == 1u);
    CHECK(existing.on == EApplyOn::Existing);

    CHECK(parsed("0002_seed.fresh.sql").on == EApplyOn::Fresh);
    CHECK(parsed("0003_fix.always.sql").on == EApplyOn::Always);

    const auto repeatable = parsed("best_sale.repeatable.sql");

    CHECK(repeatable.id == "best_sale");
    CHECK_FALSE(repeatable.version);
    CHECK(repeatable.on == EApplyOn::Repeatable);
}

FLUXMT_TEST_CASE("migration file names that are refused", "[migration]") {
    CHECK(rejected("0001_seed.sql"));
    CHECK(rejected("0001_seed.exsiting.sql"));
    CHECK(rejected("1_seed.fresh.sql"));
    CHECK(rejected("00001_seed.fresh.sql"));
    CHECK(rejected("0001_.fresh.sql"));
    CHECK(rejected("0001_Seed.fresh.sql"));
    CHECK(rejected("0001_a.b.fresh.sql"));
    CHECK(rejected("seed.fresh.sql"));
    CHECK(rejected("Best_Sale.repeatable.sql"));
    CHECK(rejected(".repeatable.sql"));
    CHECK(rejected("best_sale.REPEATABLE.sql"));
    CHECK(rejected("best_sale.repeatable.txt"));

    CHECK(error_of("0001_seed.sql") == flux::EMigrationError::BadName);
}


// Transaction control ---------------------------------------------------------

FLUXMT_TEST_CASE("migration refuses transaction control", "[migration]") {
    CHECK(rejected("0001_seed.fresh.sql", "BEGIN;\nINSERT INTO t VALUES (1);\nCOMMIT;"));
    CHECK(rejected("0001_seed.fresh.sql", "  rollback ;"));
    CHECK(rejected("0001_seed.fresh.sql", "SELECT 1;\nstart   transaction;\n"));
    CHECK(rejected("0001_seed.fresh.sql", "SELECT 1;\n\n  Begin  ;"));

    CHECK(error_of("0001_seed.fresh.sql", "COMMIT;") == flux::EMigrationError::ForbiddenStatement);
}

FLUXMT_TEST_CASE("migration allows what only looks like transaction control", "[migration]") {
    CHECK_FALSE(rejected("f.repeatable.sql",
        "CREATE FUNCTION f() RETURNS void LANGUAGE plpgsql AS $$\n"
        "BEGIN\n"
        "    PERFORM 1;\n"
        "END;\n"
        "$$;"));

    CHECK_FALSE(rejected("0001_seed.fresh.sql", "BEGINNING;"));
    CHECK_FALSE(rejected("0001_seed.fresh.sql", "COMMIT PREPARED 'x';"));
    CHECK_FALSE(rejected("0001_seed.fresh.sql", "SELECT 1; COMMIT;"));
    CHECK_FALSE(rejected("0001_seed.fresh.sql", "START TRANSACTIONS;"));
}


// Directives ------------------------------------------------------------------

FLUXMT_TEST_CASE("migration directives", "[migration]") {
    const auto migration = parsed("0004_sales_banner.existing.sql",
        "-- flux: table public.sales 3f9a1c0d2b7e4410\n"
        "-- flux: drop public.old_banners\n"
        "ALTER TABLE public.sales ADD COLUMN banner TEXT;");

    REQUIRE(migration.claims.size() == 1);
    CHECK(migration.claims[0].table == "public.sales");
    CHECK(migration.claims[0].hash == 0x3f9a1c0d2b7e4410ull);
    CHECK(migration.drops == std::vector<std::string> { "public.old_banners" });
}

FLUXMT_TEST_CASE("migration directives may be written without spaces", "[migration]") {
    const auto migration = parsed("0001_x.existing.sql", "--flux:drop  a.b\n--  flux: drop\tc\nSELECT 1;");

    CHECK(migration.drops == std::vector<std::string> { "a.b", "c" });
}

FLUXMT_TEST_CASE("migration directives that are only comments", "[migration]") {
    const auto migration = parsed("0001_x.fresh.sql", "  -- flux: drop x\nSELECT 1; -- flux: drop y\n");

    CHECK(migration.claims.empty());
    CHECK(migration.drops.empty());
}

FLUXMT_TEST_CASE("migration refuses bad directives", "[migration]") {
    CHECK(rejected("0001_seed.fresh.sql", "-- flux: table public.sales 3f9a1c0d2b7e4410\nSELECT 1;"));
    CHECK(rejected("0001_x.existing.sql", "-- flux: tabel public.sales 3f9a1c0d2b7e4410\nSELECT 1;"));
    CHECK(rejected("0001_x.existing.sql", "-- flux: table public.sales 3f9a\nSELECT 1;"));
    CHECK(rejected("0001_x.existing.sql", "-- flux: table public.sales 3F9A1C0D2B7E4410\nSELECT 1;"));
    CHECK(rejected("0001_x.existing.sql", "-- flux: table Public.sales 3f9a1c0d2b7e4410\nSELECT 1;"));
    CHECK(rejected("0001_x.existing.sql", "-- flux: drop\nSELECT 1;"));
    CHECK(rejected("0001_x.existing.sql", "-- flux: drop a b\nSELECT 1;"));

    CHECK(error_of("0001_seed.fresh.sql", "-- flux: drop x\nSELECT 1;") == flux::EMigrationError::MisplacedDirective);
    CHECK(error_of("0001_x.existing.sql", "-- flux: oops\nSELECT 1;") == flux::EMigrationError::UnknownDirective);
}


// Loading ---------------------------------------------------------------------

FLUXMT_TEST_CASE("migrations are loaded and sorted", "[migration]") {
    test::TempDir dir;

    dir.write("public/0002_b.existing.sql", "SELECT 2;");
    dir.write("public/0001_a.fresh.sql", "SELECT 1;");
    dir.write("public/z_view.repeatable.sql", "SELECT 3;");
    dir.write("public/a_view.repeatable.sql", "SELECT 4;");
    dir.write("public/notes.txt", "not a migration");

    auto set = load_migrations(dir.root() / "public");

    REQUIRE(set);
    REQUIRE(set->versioned.size() == 2);
    CHECK(set->versioned[0].id == "0001_a");
    CHECK(set->versioned[1].id == "0002_b");

    REQUIRE(set->repeatable.size() == 2);
    CHECK(set->repeatable[0].id == "a_view");
    CHECK(set->repeatable[1].id == "z_view");
}

FLUXMT_TEST_CASE("a missing migrations folder is an empty set", "[migration]") {
    test::TempDir dir;

    auto set = load_migrations(dir.root() / "nowhere");

    REQUIRE(set);
    CHECK(set->versioned.empty());
    CHECK(set->repeatable.empty());
}

FLUXMT_TEST_CASE("a repeated version is refused", "[migration]") {
    test::TempDir dir;

    dir.write("public/0001_a.fresh.sql", "SELECT 1;");
    dir.write("public/0001_b.always.sql", "SELECT 2;");

    auto set = load_migrations(dir.root() / "public");

    REQUIRE_FALSE(set);
    CHECK(set.error().code() == flux::EMigrationError::DuplicateVersion);
}

FLUXMT_TEST_CASE("a bad file in the folder names its path", "[migration]") {
    test::TempDir dir;

    dir.write("public/oops.sql", "SELECT 1;");

    auto set = load_migrations(dir.root() / "public");

    REQUIRE_FALSE(set);
    CHECK(set.error().code() == flux::EMigrationError::BadName);
    CHECK(set.error().message().contains("oops.sql"));
}
