#include "fluxmt/core/scaled.hpp"

// std
#include <expected>
#include <utility>


// Implementation --------------------------------------------------------------

// scaled

flux::impl::decoded_t<ers::i64> flux::impl::decode_scaled_units(const Value& value) {
    if (const auto* units = value.get_if<ers::i64>())
        return *units;

    if (const auto* units = value.get_if<ers::u64>()) {
        if (!std::in_range<ers::i64>(*units))
            return std::unexpected(out_of_range("scaled integer", value));

        return static_cast<ers::i64>(*units);
    }

    return std::unexpected(mismatch("scaled integer", value));
}


// decimal

flux::Value flux::impl::encode_decimal(ers::i64 units, int scale) {
    return encode_numeric(to_numeric(units, scale));
}
