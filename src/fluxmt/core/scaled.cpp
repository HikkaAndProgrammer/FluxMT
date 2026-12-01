#include "fluxmt/core/scaled.hpp"

// std
#include <limits>

// fluxmt
#include <fluxmt/core/numeric.hpp>
#include <fluxmt/core/read/error_code.hpp>


// Implementation --------------------------------------------------------------

// scaled

ers::Result<ers::i64> flux::impl::to_scaled_units(const Value& value) {
    if (const auto* units = value.get_if<ers::i64>())
        return *units;

    if (const auto* units = value.get_if<ers::u64>()) {
        if (*units > static_cast<ers::u64>(std::numeric_limits<ers::i64>::max())) {
            return ers::make_error(EReadError::OutOfRange, "{} does not fit i64",
                *units);
        }

        return static_cast<ers::i64>(*units);
    }

    if (value.is_null())
        return ers::make_error(EReadError::NullValue, "wanted scaled integer, got null");

    return ers::make_error(EReadError::TypeMismatch, "wanted scaled integer, got value of another kind");
}


// decimal

flux::Value flux::impl::to_decimal_value(ers::i64 units, int scale) {
    return ext::value_traits<numeric_t>::to_value(to_numeric(units, scale));
}

ers::Result<ers::i64> flux::impl::to_decimal_units(const Value& value, int scale) {
    return try_i64(ERS_TRY(ext::value_traits<numeric_t>::from_value(value)), scale);
}
