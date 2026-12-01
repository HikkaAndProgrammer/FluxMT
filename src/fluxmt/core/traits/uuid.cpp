#include "fluxmt/core/traits/uuid.hpp"

// std
#include <expected>
#include <string>


// Implementation --------------------------------------------------------------

flux::impl::decoded_t<ers::uuid> flux::impl::decode_uuid(const Value& value) {
    if (const auto* id = value.get_if<ers::uuid>())
        return *id;

    if (const auto* text = value.get_if<std::string>()) {
        if (auto id = ers::maybe_uuid(*text))
            return *id;
    }

    return std::unexpected(mismatch("uuid", value));
}
