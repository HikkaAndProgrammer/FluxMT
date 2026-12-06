// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <atomic>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

// ers
#include <erslib/core/localization.hpp>

// fluxmt
#include <fluxmt/query.hpp>

// test
#include "support/test_case.hpp"


// Details ---------------------------------------------------------------------

namespace {
    namespace fs = std::filesystem;


    class TestDialect final : public flux::ext::Dialect {
    public:
        TestDialect(std::string name, std::string prefix) :
            _name(std::move(name)),
            _prefix(std::move(prefix)) {
        }


        std::string_view name() const noexcept override { return _name; }
        std::string placeholder(size_t index) const override { return _prefix + std::to_string(index); }

        std::unique_ptr<flux::ext::Context> make_context() const override {
            return std::make_unique<flux::ext::Context>(*this);
        }


    private:
        std::string _name;
        std::string _prefix;
    };

    const TestDialect pg("postgres", "$");
    const TestDialect lite("sqlite", "?");
    const TestDialect other("other", "$");


    class TempDir {
    public:
        TempDir() {
            static std::atomic<size_t> counter = 0;

            _root = fs::temp_directory_path() / std::format("fluxmt_store_{}_{}",
                std::chrono::steady_clock::now().time_since_epoch().count(), counter++);

            fs::create_directories(_root);
        }

        ~TempDir() {
            std::error_code ec;
            fs::remove_all(_root, ec);
        }

        TempDir(const TempDir&) = delete;
        TempDir& operator=(const TempDir&) = delete;


        const fs::path& root() const noexcept { return _root; }

        void write(std::string_view relative, std::string_view text) const {
            const auto file = _root / relative;
            fs::create_directories(file.parent_path());

            std::ofstream(file, std::ios::binary | std::ios::trunc) << text;
        }


    private:
        fs::path _root;
    };


    class Fixture {
    public:
        TempDir dir;
        ers::LocaleTable table;
        flux::QueryStore store;


        Fixture() :
            table({ .fallback_locale = "postgres" }) {
            dir.write("_common/queries/ping.sql", "SELECT 1");
            dir.write("postgres/queries/pg_only.sql", "SELECT now()");
            dir.write("sqlite/queries/lite_only.sql", "SELECT 2");

            store.attach(table).or_throw();
        }


        ers::LocaleTable::reload_report_t reload() {
            auto report = table.reload(dir.root()).or_throw();
            store.publish(table).or_throw();

            return report;
        }

        void write(std::string_view relative, std::string_view text) const {
            dir.write(relative, text);
        }
    };
}


// Rendering -------------------------------------------------------------------

FLUXMT_TEST_CASE("stored query renders the placeholders of each dialect", "[query][store]") {
    Fixture f;
    f.write("_common/queries/user/find.sql", "SELECT * FROM users WHERE id = $1 AND name = $2 OR id = $1");
    f.reload();

    const auto find = f.store.ref("user.find");
    const auto bound = find.bind(7, std::string("ann"));

    const auto on_pg = bound.to_statement(pg);
    const auto on_lite = bound.to_statement(lite);

    REQUIRE(on_pg);
    REQUIRE(on_lite);

    CHECK(on_pg->text == "SELECT * FROM users WHERE id = $1 AND name = $2 OR id = $1");
    CHECK(on_lite->text == "SELECT * FROM users WHERE id = ?1 AND name = ?2 OR id = ?1");

    const std::vector<flux::Value> params { 7, std::string("ann") };

    CHECK(on_pg->params == params);
    CHECK(on_lite->params == params);
}

FLUXMT_TEST_CASE("stored query leaves a dollar that is not a placeholder", "[query][store]") {
    const std::string head =
        "SELECT '$9', \"col$2\", $$ $3 $$, $tag$ $4 $tag$, /* $5 /* $6 */ */ 1 -- $7\n"
        "FROM foo$8 WHERE a = ";

    Fixture f;
    f.write("_common/queries/odd.sql", head + "$1");
    f.reload();

    const auto bound = f.store.ref("odd").bind(1);

    const auto on_pg = bound.to_statement(pg);
    const auto on_lite = bound.to_statement(lite);

    REQUIRE(on_pg);
    REQUIRE(on_lite);

    CHECK(on_pg->text == head + "$1");
    CHECK(on_lite->text == head + "?1");
}


// Arguments and labels --------------------------------------------------------

FLUXMT_TEST_CASE("stored query checks its arguments and its label", "[query][store]") {
    Fixture f;
    f.write("_common/queries/user/find.sql", "SELECT * FROM users WHERE id = $1 AND name = $2");
    f.reload();

    const auto few = f.store.ref("user.find").bind(1).to_statement(pg);

    REQUIRE_FALSE(few);
    CHECK(few.error().code() == flux::EQueryError::ArgumentMismatch);

    const auto many = f.store.ref("user.find").bind(1, 2, 3).to_statement(pg);

    REQUIRE_FALSE(many);
    CHECK(many.error().code() == flux::EQueryError::ArgumentMismatch);

    const auto unknown = f.store.ref("user.nobody").bind().to_statement(pg);

    REQUIRE_FALSE(unknown);
    CHECK(unknown.error().code() == flux::EQueryError::UnknownLabel);
    CHECK(unknown.error().message().contains("user.nobody"));

    const flux::QueryStore unpublished;
    const auto early = unpublished.ref("ping").bind().to_statement(pg);

    REQUIRE_FALSE(early);
    CHECK(early.error().code() == flux::EQueryError::NotPublished);
}


// Dialects --------------------------------------------------------------------

FLUXMT_TEST_CASE("stored query takes the text of its dialect and falls back to the common one", "[query][store]") {
    Fixture f;
    f.write("_common/queries/greet.sql", "SELECT 'common'");
    f.write("postgres/queries/greet.sql", "SELECT 'pg'");
    f.reload();

    const auto greet = f.store.ref("greet").bind();

    CHECK(greet.to_statement(pg)->text == "SELECT 'pg'");
    CHECK(greet.to_statement(lite)->text == "SELECT 'common'");

    const auto only_pg = f.store.ref("pg_only").bind();

    CHECK(only_pg.to_statement(pg)->text == "SELECT now()");
    CHECK(only_pg.to_statement(lite)->text == "SELECT now()");

    const auto only_lite = f.store.ref("lite_only").bind();

    CHECK(only_lite.to_statement(lite)->text == "SELECT 2");
    CHECK(only_lite.to_statement(pg).error().code() == flux::EQueryError::UnknownLabel);
}

FLUXMT_TEST_CASE("stored query of an unknown dialect reads the fallback locale", "[query][store]") {
    Fixture f;
    f.reload();

    const auto r = f.store.ref("pg_only").bind().to_statement(other);

    REQUIRE(r);
    CHECK(r->text == "SELECT now()");
}


// Validation ------------------------------------------------------------------

FLUXMT_TEST_CASE("stored query domain with a malformed text is rejected and the previous one is kept", "[query][store]") {
    struct bad_t {
        std::string_view name;
        std::string_view text;
    };

    const bad_t cases[] = {
        { .name = "empty", .text = "  \n" },
        { .name = "unterminated quote", .text = "SELECT 'oops" },
        { .name = "unterminated comment", .text = "SELECT 1 /* oops" },
        { .name = "unterminated dollar quote", .text = "SELECT $tag$ oops" },
        { .name = "placeholder zero", .text = "SELECT $0" },
        { .name = "placeholder too big", .text = "SELECT $70000" },
        { .name = "hole in numbering", .text = "SELECT $1, $3" },
    };

    for (const auto& c : cases) {
        INFO(c.name);

        Fixture f;
        f.reload();

        f.write("_common/queries/bad.sql", c.text);

        const auto report = f.reload();

        REQUIRE(report.rejected.size() == 1);
        CHECK(report.rejected.front().domain == "queries");
        CHECK(report.rejected.front().reason.contains("bad"));

        const auto kept = f.store.ref("ping").bind().to_statement(pg);

        REQUIRE(kept);
        CHECK(kept->text == "SELECT 1");

        CHECK_FALSE(f.store.ref("bad").bind().to_statement(pg));
    }
}


// Publishing ------------------------------------------------------------------

FLUXMT_TEST_CASE("stored query catalog is replaced only when a text changes", "[query][store]") {
    Fixture f;
    f.write("_common/queries/user/find.sql", "SELECT 1 WHERE id = $1");
    f.reload();

    const auto find = f.store.ref("user.find");
    const auto before = f.store.current();

    REQUIRE(before);
    CHECK(find.bind(1).to_statement(pg)->text == "SELECT 1 WHERE id = $1");

    f.reload();

    CHECK(f.store.current() == before);

    f.write("_common/queries/user/find.sql", "SELECT 2 WHERE id = $1 AND deleted = false");
    f.reload();

    CHECK(f.store.current() != before);
    CHECK(find.bind(1).to_statement(pg)->text == "SELECT 2 WHERE id = $1 AND deleted = false");
}

FLUXMT_TEST_CASE("stored query ref reuses its prepared text until the catalog changes", "[query][store]") {
    Fixture f;
    f.write("_common/queries/user/find.sql", "SELECT 1 WHERE id = $1");
    f.reload();

    const auto find = f.store.ref("user.find");

    const auto first = find.resolve(pg);
    const auto second = find.resolve(pg);

    REQUIRE(first);
    REQUIRE(second);
    CHECK(first->get() == second->get());

    const auto on_lite = find.resolve(lite);

    REQUIRE(on_lite);
    CHECK(on_lite->get() != first->get());
    CHECK(*(*on_lite)->text != *(*first)->text);

    f.write("_common/queries/user/find.sql", "SELECT 3 WHERE id = $1 AND deleted = false");
    f.reload();

    const auto third = find.resolve(lite);

    REQUIRE(third);
    CHECK(third->get() != on_lite->get());
}


// Label -----------------------------------------------------------------------

FLUXMT_TEST_CASE("stored query labels its statement with its label", "[query][store]") {
    Fixture f;
    f.write("_common/queries/user/find.sql", "SELECT 1 WHERE id = $1");
    f.reload();

    const auto r = f.store.ref("user.find").bind(1).to_statement(pg);

    REQUIRE(r);
    CHECK(r->label == "user.find");
}
