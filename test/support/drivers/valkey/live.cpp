#include "support/drivers/valkey/live.hpp"

// support
#include "support/livedb.hpp"

// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <cstdlib>
#include <format>
#include <print>
#include <random>


#ifndef FLUXMT_TEST_VALKEY_HOST_DEFAULT
#define FLUXMT_TEST_VALKEY_HOST_DEFAULT ""
#define FLUXMT_TEST_VALKEY_PORT_DEFAULT ""
#define FLUXMT_TEST_VALKEY_DB_DEFAULT ""
#endif


// Details ---------------------------------------------------------------------

namespace {
    std::string setting(const char* name, const char* compiled) {
        const char* value = std::getenv(name);
        return value && *value ? value : compiled;
    }

    std::string make_prefix() {
        std::random_device rd;
        return std::format("fluxmt_t_{:08x}{:08x}:", rd(), rd());
    }
}


// Implementation --------------------------------------------------------------

flux::valkey::options_t test::live::require_options() {
    auto host = setting("FLUXMT_TEST_VALKEY_HOST", FLUXMT_TEST_VALKEY_HOST_DEFAULT);
    if (host.empty())
        SKIP("FLUXMT_TEST_VALKEY_HOST is not set");

    test::live::start_database("valkey");


    flux::valkey::options_t opts;

    opts.host = std::move(host);

    if (auto port = setting("FLUXMT_TEST_VALKEY_PORT", FLUXMT_TEST_VALKEY_PORT_DEFAULT); !port.empty())
        opts.port = static_cast<ers::u16>(std::stoi(port));
    if (auto db = setting("FLUXMT_TEST_VALKEY_DB", FLUXMT_TEST_VALKEY_DB_DEFAULT); !db.empty())
        opts.db = std::stoi(db);

    return opts;
}

test::live::Sandbox::Sandbox(flux::pool_options_t pool_opts) :
    _db(require_options(), pool_opts),
    _prefix(make_prefix()) {
}

test::live::Sandbox::~Sandbox() {
    auto dropped = flux::try_with_tx(_db, [&](flux::valkey::session& s) {
        std::string cursor = "0";

        do {
            const auto reply = s.exec({ "SCAN", cursor, "MATCH", _prefix + "*", "COUNT", 100 });
            const auto& page = *reply.get_if<flux::value_array_t>();

            cursor = *page.at(0).get_if<std::string>();
            const auto& keys = *page.at(1).get_if<flux::value_array_t>();

            if (!keys.empty()) {
                flux::value_array_t argv { flux::Value("DEL") };
                argv.insert(argv.end(), keys.begin(), keys.end());
                s.exec(argv);
            }
        } while (cursor != "0");
    }, "sandbox drop");

    if (!dropped)
        std::println(stderr, "sandbox {} was not dropped: {}", _prefix, dropped.error().message());
}

std::string test::live::Sandbox::key(std::string_view name) const {
    return _prefix + std::string(name);
}

flux::Value test::live::Sandbox::run(std::initializer_list<flux::Value> args) {
    return flux::with_tx(_db, [&](flux::valkey::session& s) {
        return s.exec(args);
    }, "run");
}
