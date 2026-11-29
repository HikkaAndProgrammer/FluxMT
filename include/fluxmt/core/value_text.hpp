#pragma once

// std
#include <string>

// ers
#include <erslib/core/type/time.hpp>
#include <erslib/core/type/uuid.hpp>

// export
#include <fluxmt/export.hpp>


namespace flux::impl {
    FLUXMT_EXPORT std::string date_to_text(const ers::date_t& value);
    FLUXMT_EXPORT std::string timestamp_to_text(const ers::timestamp_t& value);
    FLUXMT_EXPORT std::string uuid_to_text(const ers::uuid& value);

    FLUXMT_EXPORT ers::maybe<ers::date_t> date_from_text(std::string_view text);
    FLUXMT_EXPORT ers::maybe<ers::timestamp_t> timestamp_from_text(std::string_view text);
    FLUXMT_EXPORT ers::maybe<ers::uuid> uuid_from_text(std::string_view text);
}


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::date_to_text;
    using impl::timestamp_to_text;
    using impl::uuid_to_text;

    using impl::date_from_text;
    using impl::timestamp_from_text;
    using impl::uuid_from_text;
}
