#include "fluxmt/core/traits/string.hpp"

// std
#include <expected>


// Implementation --------------------------------------------------------------

flux::impl::decoded_t<std::string> flux::impl::decode_string(const Value& value) {
    if (const auto* text = value.get_if<std::string>())
        return *text;

    if (const auto* custom = value.get_if<custom_value_t>())
        return custom->text;

    return std::unexpected(mismatch("string", value));
}
