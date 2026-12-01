#include "fluxmt/core/traits/floating.hpp"

// std
#include <expected>

// fluxmt
#include <fluxmt/core/numeric.hpp>


// Implementation --------------------------------------------------------------

flux::impl::decoded_t<ers::f64> flux::impl::decode_f64(const Value& value) {
    if (const auto* number = value.get_if<ers::f64>())
        return *number;

    if (const auto* number = value.get_if<ers::i64>())
        return static_cast<ers::f64>(*number);

    if (const auto* number = value.get_if<ers::u64>())
        return static_cast<ers::f64>(*number);

    if (const auto* custom = value.get_if<custom_value_t>(); custom && custom->type == numeric_type) {
        if (auto number = maybe_numeric(custom->text)) {
            if (auto converted = maybe_f64(*number))
                return *converted;

            return std::unexpected(out_of_range("float", value));
        }
    }

    return std::unexpected(mismatch("float", value));
}
