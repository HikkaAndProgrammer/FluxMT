#include "fluxmt/core/read/failure.hpp"

// std
#include <format>
#include <iterator>
#include <string>
#include <string_view>
#include <variant>


// Details ---------------------------------------------------------------------

namespace {
    inline constexpr std::string_view value_type_names[] = {
        "null", "bool", "i64", "u64", "f64", "string", "bytes",
        "date", "timestamp", "uuid", "array", "map", "custom",
    };

    static_assert(std::size(value_type_names) == std::variant_size_v<flux::Value::storage_t>,
        "value_type_names must follow Value::storage_t");


    std::string printable(const flux::Value& value) {
        if (const auto* number = value.get_if<ers::i64>())
            return std::to_string(*number);

        if (const auto* number = value.get_if<ers::u64>())
            return std::to_string(*number);

        if (const auto* number = value.get_if<ers::f64>())
            return std::format("{}", *number);

        if (const auto* text = value.get_if<std::string>())
            return std::format("'{}'", *text);

        if (const auto* custom = value.get_if<flux::custom_value_t>())
            return custom->text;

        return std::string(flux::impl::type_name(value));
    }
}


// Implementation --------------------------------------------------------------

// Free functions

std::string_view flux::impl::type_name(const Value& value) noexcept {
    return value_type_names[value.index()];
}


// read_failure_t

ers::Diagnostic flux::impl::read_failure_t::operator()() const {
    if (code == EReadError::NullValue)
        return ers::make_error(code, "wanted {}, got null", wanted);

    if (code == EReadError::OutOfRange)
        return ers::make_error(code, "{} does not fit {}", printable(got), wanted);

    if (const auto* text = got.get_if<std::string>())
        return ers::make_error(code, "wanted {}, got string '{}'", wanted, *text);

    if (const auto* custom = got.get_if<custom_value_t>())
        return ers::make_error(code, "wanted {}, got {} '{}'", wanted, custom->type, custom->text);

    return ers::make_error(code, "wanted {}, got {}", wanted, type_name(got));
}


// Specific errors

flux::impl::read_failure_t flux::impl::mismatch(std::string_view wanted, const Value& got) noexcept {
    return {
        .code   = got.is_null() ? EReadError::NullValue : EReadError::TypeMismatch,
        .wanted = wanted,
        .got    = got
    };
}

flux::impl::read_failure_t flux::impl::out_of_range(std::string_view wanted, const Value& got) noexcept {
    return {
        .code   = EReadError::OutOfRange,
        .wanted = wanted,
        .got    = got
    };
}
