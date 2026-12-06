// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <algorithm>
#include <chrono>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// quill
#include <quill/Frontend.h>

// ers
#include <erslib/logging/factory.hpp>

// fluxmt
#include <fluxmt/core/log.hpp>

// test
#include "support/temp_dir.hpp"
#include "support/test_case.hpp"


// Details ---------------------------------------------------------------------

namespace {
    using namespace std::chrono_literals;

    struct HookGuard {
        HookGuard() { flux::set_log_hook({}); }
        ~HookGuard() { flux::set_log_hook({}); }
    };

    struct seen_t {
        std::string label;
        std::string text;
        std::string error;
    };

    flux::log_t entry_of(std::string_view label, std::string_view text, std::string_view error = {}) {
        return {
            .backend  = "sqlite",
            .label    = label,
            .text     = text,
            .params   = 2,
            .duration = std::chrono::microseconds(1500),
            .error    = error,
        };
    }

    quill::Logger* logger_in(const test::TempDir& dir, const char* name) {
        return ers::logging::make_logger({
            .name              = name,
            .file              = dir.root() / "lines.log",
            .pattern           = "%(message)",
            .mirror_to_console = false,
        });
    }

    size_t count_of(std::string_view text, char c) {
        return static_cast<size_t>(std::ranges::count(text, c));
    }
}


// Hook ------------------------------------------------------------------------

FLUXMT_TEST_CASE("log hook is empty until it is set and after it is cleared", "[log]") {
    HookGuard guard;

    CHECK(flux::impl::log_hook() == nullptr);

    flux::set_log_hook([](const flux::log_t&) {});
    CHECK(flux::impl::log_hook() != nullptr);

    flux::set_log_hook({});
    CHECK(flux::impl::log_hook() == nullptr);
}

FLUXMT_TEST_CASE("log hook gets the entry it is called with", "[log]") {
    HookGuard guard;

    std::vector<seen_t> seen;

    flux::set_log_hook([&](const flux::log_t& e) {
        seen.push_back({ std::string(e.label), std::string(e.text), std::string(e.error) });
    });

    const auto hook = flux::impl::log_hook();
    REQUIRE(hook);

    flux::impl::emit_log(*hook, entry_of("user.find", "SELECT 1"));
    flux::impl::emit_log(*hook, entry_of("user.save", "UPDATE t SET a = 1", "boom"));

    REQUIRE(seen.size() == 2);
    CHECK(seen[0].label == "user.find");
    CHECK(seen[0].text == "SELECT 1");
    CHECK(seen[0].error.empty());
    CHECK(seen[1].label == "user.save");
    CHECK(seen[1].error == "boom");
}

FLUXMT_TEST_CASE("log hook that was taken stays valid after the hook is replaced", "[log]") {
    HookGuard guard;

    int first = 0;
    int second = 0;

    flux::set_log_hook([&](const flux::log_t&) { ++first; });

    const auto taken = flux::impl::log_hook();
    REQUIRE(taken);

    flux::set_log_hook([&](const flux::log_t&) { ++second; });

    flux::impl::emit_log(*taken, entry_of("a", "SELECT 1"));
    flux::impl::emit_log(*flux::impl::log_hook(), entry_of("a", "SELECT 1"));

    CHECK(first == 1);
    CHECK(second == 1);
}

FLUXMT_TEST_CASE("emit_log swallows what the hook throws", "[log]") {
    const flux::log_fn throwing = [](const flux::log_t&) { throw std::runtime_error("boom"); };

    CHECK_NOTHROW(flux::impl::emit_log(throwing, entry_of("a", "SELECT 1")));
}


// Quill sink ------------------------------------------------------------------

FLUXMT_TEST_CASE("log_to writes one line per entry", "[log]") {
    test::TempDir dir;

    auto* logger = logger_in(dir, "fluxmt.test.lines");
    const auto log = flux::log_to(logger);

    log(entry_of("user.find", "SELECT * FROM users WHERE id = $1"));
    log(entry_of("", "SELECT 1\n+ 1"));
    log(entry_of("user.save", "UPDATE users SET a = 1", "no such table\nsecond line"));

    logger->flush_log();

    const auto text = dir.read_all();

    CHECK(count_of(text, '\n') == 3);

    CHECK(text.contains("sqlite user.find 1.500ms SELECT * FROM users WHERE id = $1"));
    CHECK(text.contains("sqlite - 1.500ms SELECT 1 + 1"));

    CHECK(text.contains("sqlite user.save 1.500ms"));
    CHECK(text.contains("UPDATE users SET a = 1"));
    CHECK(text.contains("FAILED"));
    CHECK(text.contains("no such table second line"));
}

FLUXMT_TEST_CASE("log_to_file makes the folder and writes to the file", "[log]") {
    test::TempDir dir;

    const auto path = dir.root() / "nested" / "sql.log";

    const auto log = flux::log_to_file(path);
    log(entry_of("user.find", "SELECT 1"));

    quill::Frontend::get_logger(std::format("fluxmt.sql:{}", path.generic_string()))->flush_log();

    const auto text = dir.read_all("nested");

    CHECK(text.contains("sqlite user.find 1.500ms SELECT 1"));
}
