#include "fluxmt/core/traits/integer.hpp"

// std
#include <expected>
#include <utility>

// fluxmt
#include <fluxmt/core/numeric.hpp>


// Implementation --------------------------------------------------------------

flux::impl::decoded_t<ers::i64> flux::impl::decode_signed(const Value& value) {
    if (const auto* number = value.get_if<ers::i64>())
        return *number;

    if (const auto* number = value.get_if<ers::u64>()) {
        if (!std::in_range<ers::i64>(*number))
            return std::unexpected(out_of_range("integer", value));

        return static_cast<ers::i64>(*number);
    }

    if (const auto* custom = value.get_if<custom_value_t>(); custom && custom->type == numeric_type) {
        if (auto number = maybe_numeric(custom->text)) {
            if (auto units = maybe_i64(*number))
                return *units;

            return std::unexpected(out_of_range("integer", value));
        }
    }

    return std::unexpected(mismatch("integer", value));
}

flux::impl::decoded_t<ers::u64> flux::impl::decode_unsigned(const Value& value) {
    if (const auto* number = value.get_if<ers::u64>())
        return *number;

    if (const auto* number = value.get_if<ers::i64>()) {
        if (*number < 0)
            return std::unexpected(out_of_range("integer", value));

        return static_cast<ers::u64>(*number);
    }

    if (const auto* custom = value.get_if<custom_value_t>(); custom && custom->type == numeric_type) {
        if (auto number = maybe_numeric(custom->text)) {
            if (auto units = maybe_u64(*number))
                return *units;

            return std::unexpected(out_of_range("integer", value));
        }
    }

    return std::unexpected(mismatch("integer", value));
}
