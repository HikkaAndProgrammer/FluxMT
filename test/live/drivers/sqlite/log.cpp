// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <chrono>
#include <cstddef>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

// ers
#include <erslib/core/type/time.hpp>

// fluxmt
#include <fluxmt/drivers/sqlite.hpp>

// test
#include "support/drivers/sqlite/db.hpp"
#include "support/test_case.hpp"


// Details ---------------------------------------------------------------------

namespace {
    using namespace std::chrono_literals;
    namespace sq = flux::sqlite;

    struct entry_t {
        std::string backend;
        std::string label;
        std::string text;
        std::string error;
        size_t params;
        ers::duration_t duration;
    };

    class Capture {
    public:
        Capture() {
            flux::set_log_hook([this](const flux::log_t& e) {
                std::scoped_lock lock(_mutex);

                _entries.push_back({
                    std::string(e.backend), std::string(e.label), std::string(e.text), std::string(e.error),
                    e.params, e.duration
                });
            });
        }

        ~Capture() {
            flux::set_log_hook({});
        }

        Capture(const Capture&) = delete;
        Capture& operator=(const Capture&) = delete;


        std::vector<entry_t> entries() const {
            std::scoped_lock lock(_mutex);
            return _entries;
        }


    private:
        mutable std::mutex _mutex;
        std::vector<entry_t> _entries;
    };

    sq::Database open_db(const test::TempDb& file) {
        return sq::Database(file.options(), {
            .min_size        = 0,
            .max_size        = 2,
            .acquire_timeout = 500ms
        });
    }
}


// Log -------------------------------------------------------------------------

FLUXMT_TEST_CASE("log sees the text, the parameter count and the label", "[sqlite][log]") {
    test::TempDb file;
    auto db = open_db(file);

    Capture log;

    flux::with_query(db, flux::statement_t { .label = "sum", .text = "SELECT ?1 + ?2", .params = { 2, 3 } });

    const auto entries = log.entries();

    REQUIRE(entries.size() == 1);
    CHECK(entries[0].backend == "sqlite");
    CHECK(entries[0].label == "sum");
    CHECK(entries[0].text == "SELECT ?1 + ?2");
    CHECK(entries[0].params == 2);
    CHECK(entries[0].error.empty());
    CHECK(entries[0].duration >= ers::duration_t::zero());
}

FLUXMT_TEST_CASE("log takes the label of the transaction when the statement has none", "[sqlite][log]") {
    test::TempDb file;
    auto db = open_db(file);

    Capture log;

    flux::with_query(db, flux::statement_t { .text = "SELECT 1" }, "tx.label");
    flux::with_query(db, flux::statement_t { .label = "own", .text = "SELECT 2" }, "tx.label");

    const auto entries = log.entries();

    REQUIRE(entries.size() == 2);
    CHECK(entries[0].label == "tx.label");
    CHECK(entries[1].label == "own");
}

FLUXMT_TEST_CASE("log has no label for a statement that has none anywhere", "[sqlite][log]") {
    test::TempDb file;
    auto db = open_db(file);

    Capture log;

    flux::with_query(db, flux::statement_t { .text = "SELECT 1" });

    const auto entries = log.entries();

    REQUIRE(entries.size() == 1);
    CHECK(entries[0].label.empty());
}

FLUXMT_TEST_CASE("log records a failure and the exception still propagates", "[sqlite][log]") {
    test::TempDb file;
    auto db = open_db(file);

    Capture log;

    REQUIRE_THROWS(flux::with_query(db, flux::statement_t { .label = "bad", .text = "SELECT * FROM missing" }));

    const auto entries = log.entries();

    REQUIRE(entries.size() == 1);
    CHECK(entries[0].label == "bad");
    CHECK(entries[0].text == "SELECT * FROM missing");
    CHECK_FALSE(entries[0].error.empty());
}

FLUXMT_TEST_CASE("log logs every statement of a transaction", "[sqlite][log]") {
    test::TempDb file;
    auto db = open_db(file);

    Capture log;

    flux::with_tx(db, [](sq::transaction& tx) {
        flux::with_query(tx, flux::statement_t { .text = "CREATE TABLE t (a INTEGER)" }, "create");
        flux::with_query(tx, flux::statement_t { .text = "INSERT INTO t VALUES (?1)", .params = { 5 } }, "insert");
    });

    const auto entries = log.entries();

    REQUIRE(entries.size() == 2);
    CHECK(entries[0].label == "create");
    CHECK(entries[1].label == "insert");
    CHECK(entries[1].params == 1);
}

FLUXMT_TEST_CASE("log is silent and queries work without a hook", "[sqlite][log]") {
    test::TempDb file;
    auto db = open_db(file);

    flux::set_log_hook({});

    const auto result = flux::with_query(db, flux::statement_t { .text = "SELECT 1" });

    CHECK(result.native().rows.size() == 1);
}
