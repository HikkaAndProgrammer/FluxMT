#include "fluxmt/core/traits/bytes.hpp"

// std
#include <expected>


// Implementation --------------------------------------------------------------

flux::impl::decoded_t<flux::value_bytes_t> flux::impl::decode_bytes(const Value& value) {
    if (const auto* bytes = value.get_if<value_bytes_t>())
        return *bytes;

    return std::unexpected(mismatch("bytes", value));
}
