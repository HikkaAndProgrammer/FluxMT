#include "fluxmt/core/traits/value.hpp"

// std
#include <expected>


// Implementation --------------------------------------------------------------

flux::impl::decoded_t<flux::custom_value_t> flux::impl::decode_custom(const Value& value) {
    if (const auto* custom = value.get_if<custom_value_t>())
        return *custom;

    return std::unexpected(mismatch("custom value", value));
}
