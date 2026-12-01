#include "fluxmt/core/traits/date.hpp"

// std
#include <expected>
#include <string>

// ers
#include <erslib/core/convert/pg_time.hpp>


// Implementation --------------------------------------------------------------

flux::impl::decoded_t<ers::date_t> flux::impl::decode_date(const Value& value) {
    if (const auto* day = value.get_if<ers::date_t>())
        return *day;

    if (const auto* text = value.get_if<std::string>()) {
        if (auto day = ers::maybe_date(*text))
            return *day;
    }

    return std::unexpected(mismatch("date", value));
}
