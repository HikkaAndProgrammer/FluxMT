#include "fluxmt/core/traits/time.hpp"

// std
#include <expected>
#include <string>

// ers
#include <erslib/core/convert/pg_time.hpp>


// Implementation --------------------------------------------------------------

flux::impl::decoded_t<ers::timestamp_t> flux::impl::decode_timestamp(const Value& value) {
    if (const auto* moment = value.get_if<ers::timestamp_t>())
        return *moment;

    if (const auto* text = value.get_if<std::string>()) {
        if (auto moment = ers::maybe_timestamp(*text, false))
            return *moment;
    }

    return std::unexpected(mismatch("timestamp", value));
}
