#include "fluxmt/drivers/valkey/read.hpp"

// std
#include <charconv>
#include <cstddef>
#include <expected>
#include <string>
#include <string_view>
#include <system_error>


// Details ---------------------------------------------------------------------

namespace {
    using flux::Value;

    bool is_integral_text(std::string_view text) {
        if (text.starts_with('-'))
            text.remove_prefix(1);

        return !text.empty() && text.find_first_not_of("0123456789") == std::string_view::npos;
    }

    template<typename T>
    bool parse(std::string_view text, T& out) {
        const char* last = text.data() + text.size();
        auto [end, code] = std::from_chars(text.data(), last, out);

        return code == std::errc {} && end == last;
    }
}


// Implementation --------------------------------------------------------------

flux::impl::decoded_t<flux::Value> flux::impl::valkey::parse_reply_text(EReplyText kind, const Value& reply) {
    const std::string_view text = *reply.get_if<std::string>();

    switch (kind) {
        case EReplyText::Integer: {
            if (ers::i64 number; parse(text, number))
                return Value(number);

            if (ers::u64 number; parse(text, number))
                return Value(number);

            if (is_integral_text(text))
                return std::unexpected(out_of_range("integer", reply));

            return std::unexpected(mismatch("integer", reply));
        }

        case EReplyText::Float: {
            if (ers::f64 number; parse(text, number))
                return Value(number);

            return std::unexpected(mismatch("float", reply));
        }

        case EReplyText::Bool: {
            if (text == "1")
                return Value(true);

            if (text == "0")
                return Value(false);

            return std::unexpected(mismatch("bool", reply));
        }

        case EReplyText::Bytes: {
            const auto* first = reinterpret_cast<const std::byte*>(text.data());

            return Value(value_bytes_t(first, first + text.size()));
        }
    }

    return std::unexpected(mismatch("value", reply));
}
