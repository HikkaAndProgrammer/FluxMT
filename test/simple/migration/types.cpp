// catch2
#include <catch2/catch_test_macros.hpp>

// std
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

// ers
#include <erslib/core/type/general.hpp>
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/migration.hpp>

// test
#include "support/test_case.hpp"


// Compile-time checks ---------------------------------------------------------

static_assert(flux::impl::declaration_format == 1);

static_assert(std::is_same_v<flux::EApplyOn, flux::impl::EApplyOn>);
static_assert(std::is_same_v<flux::EMigrationEvent, flux::impl::EMigrationEvent>);
static_assert(std::is_same_v<flux::migration_report_t, std::vector<flux::migration_event_t>>);

static_assert(flux::impl::to_string(flux::EMigrationEvent::Applied) == "applied");
static_assert(flux::impl::to_string(flux::EMigrationEvent::Stamped) == "stamped");
static_assert(flux::impl::to_string(flux::EMigrationEvent::Skipped) == "skipped");
static_assert(flux::impl::to_string(flux::EMigrationEvent::Edited) == "edited after being applied");
static_assert(flux::impl::to_string(flux::EMigrationEvent::Adopted) == "adopted");
static_assert(flux::impl::to_string(flux::EMigrationEvent::Accepted) == "declaration accepted");

static_assert(flux::migration_target_t{}.tables.empty());
static_assert(flux::migration_target_t{}.extensions.empty());
static_assert(flux::table_declaration_t{}.hash == 0);
static_assert(flux::table_declaration_t{}.indexes.empty());


// Tests -----------------------------------------------------------------------

FLUXMT_TEST_CASE("migration options start strict", "[core]") {
    const flux::migrate_options_t options;

    CHECK(options.baseline.empty());
    CHECK_FALSE(options.adopt);
    CHECK_FALSE(options.accept_declarations);
}

FLUXMT_TEST_CASE("migration baseline is found by a string_view", "[core]") {
    flux::migrate_options_t options;
    options.baseline.emplace("public", 3);

    const auto found = options.baseline.find(std::string_view("public"));

    REQUIRE(found != options.baseline.end());
    CHECK(found->second == 3);
    CHECK(options.baseline.find(std::string_view("onec")) == options.baseline.end());
}

FLUXMT_TEST_CASE("a migration starts as an existing one without a version", "[core]") {
    const flux::impl::migration_t migration;

    CHECK(migration.id.empty());
    CHECK_FALSE(migration.version.has_value());
    CHECK(migration.on == flux::EApplyOn::Existing);
    CHECK(migration.checksum == 0);
    CHECK(migration.claims.empty());
    CHECK(migration.drops.empty());

    const flux::impl::migration_set_t set;

    CHECK(set.versioned.empty());
    CHECK(set.repeatable.empty());
}

FLUXMT_TEST_CASE("migration events compare by kind and subject", "[core]") {
    const flux::migration_event_t a{ .kind = flux::EMigrationEvent::Applied, .subject = "public/0001_x" };
    const flux::migration_event_t b{ .kind = flux::EMigrationEvent::Applied, .subject = "public/0001_x" };
    const flux::migration_event_t c{ .kind = flux::EMigrationEvent::Stamped, .subject = "public/0001_x" };

    CHECK(a == b);
    CHECK_FALSE(a == c);
}

FLUXMT_TEST_CASE("migration errors carry their messages", "[core]") {
    const auto mismatch = ers::make_error(flux::EMigrationError::Mismatch, "table '{}' differs", "orders");

    CHECK(mismatch.code() == flux::EMigrationError::Mismatch);
    CHECK(mismatch.code().message() == "Database does not match the code");

    const auto reserved = ers::make_error(flux::EMigrationError::ReservedSchema, "reserved");

    CHECK(reserved.code() == flux::EMigrationError::ReservedSchema);
    CHECK(reserved.code().message() == "Schema is reserved for flux");

    const auto step = ers::make_error(flux::EMigrationError::StepFailed, "failed");

    CHECK(step.code().message() == "Migration step failed");
    CHECK(step.code() != flux::EMigrationError::Mismatch);
}
