#include "fluxmt/core/traits/bool.hpp"

// std
#include <expected>

// fluxmt
#include <fluxmt/core/traits/integer.hpp>


// Implementation --------------------------------------------------------------

flux::impl::decoded_t<bool> flux::impl::decode_bool(const Value& value) {
    if (const auto* flag = value.get_if<bool>())
        return *flag;

    auto number = decode_signed(value);

    if (!number) {
        return std::unexpected(number.error().code == EReadError::OutOfRange
            ? out_of_range("bool", value)
            : mismatch("bool", value));
    }

    if (*number != 0 && *number != 1)
        return std::unexpected(out_of_range("bool", value));

    return *number == 1;
}
