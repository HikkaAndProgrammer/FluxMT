#pragma once

// std
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// ers
#include <erslib/core/type/general.hpp>
#include <erslib/core/type/maybe.hpp>


// Declarations ----------------------------------------------------------------

namespace flux::impl {
    inline constexpr ers::u32 declaration_format = 1;


    struct table_declaration_t {
        std::string_view name;
        std::string_view ddl;
        std::string_view text;
        std::span<const std::string_view> indexes;
        ers::u64 hash = 0;
    };

    struct recorded_table_t {
        ers::u32 format = 0;
        ers::u64 hash = 0;
        std::string text;
    };

    struct migration_target_t {
        std::string_view schema;
        std::string_view create_schema;
        std::span<const table_declaration_t> tables;
        std::span<const std::string_view> extensions;
    };
}


// Migrations ------------------------------------------------------------------

namespace flux::impl {
    enum class EApplyOn : ers::u8 {
        Existing,
        Fresh,
        Always,
        Repeatable,
    };

    struct table_claim_t {
        std::string table;
        ers::u64 hash = 0;
    };

    struct migration_t {
        std::string id;
        ers::maybe<ers::u32> version;
        EApplyOn on = EApplyOn::Existing;
        std::string sql;
        ers::u64 checksum = 0;
        std::vector<table_claim_t> claims;
        std::vector<std::string> drops;
    };

    struct migration_set_t {
        std::vector<migration_t> versioned;
        std::vector<migration_t> repeatable;
    };
}


// Options and report ----------------------------------------------------------

namespace flux::impl {
    struct migrate_options_t {
        std::map<std::string, ers::u32, std::less<>> baseline;
        bool adopt = false;
        bool accept_declarations = false;
    };


    enum class EMigrationEvent : ers::u8 {
        Applied,
        Stamped,
        Skipped,
        Edited,
        Adopted,
        Accepted,
    };

    struct migration_event_t {
        EMigrationEvent kind;
        std::string subject;

        bool operator==(const migration_event_t&) const = default;
    };

    using migration_report_t = std::vector<migration_event_t>;


    constexpr std::string_view to_string(EMigrationEvent what) {
        switch (what) {
            case EMigrationEvent::Applied:
                return "applied";

            case EMigrationEvent::Stamped:
                return "stamped";

            case EMigrationEvent::Skipped:
                return "skipped";

            case EMigrationEvent::Edited:
                return "edited after being applied";

            case EMigrationEvent::Adopted:
                return "adopted";

            case EMigrationEvent::Accepted:
                return "declaration accepted";
        }

        return {};
    }
}


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::EApplyOn;
    using impl::EMigrationEvent;
    using impl::migrate_options_t;
    using impl::migration_event_t;
    using impl::migration_report_t;
    using impl::migration_target_t;
    using impl::table_declaration_t;
}
