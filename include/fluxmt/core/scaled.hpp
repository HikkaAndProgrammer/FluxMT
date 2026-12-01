#pragma once

// std
#include <compare>
#include <limits>
#include <string>

// ers
#include <erslib/core/type/general.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/numeric.hpp>
#include <fluxmt/core/read/error_code.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>


// Implementation --------------------------------------------------------------

namespace flux::impl {
    template<int Scale>
    struct scaled_t {
        static_assert(Scale >= 0, "scale cannot be negative");

        ers::i64 units = 0;

        auto operator<=>(const scaled_t&) const = default;
    };


    FLUXMT_EXPORT ers::Result<ers::i64> to_scaled_units(const Value& value);
}


namespace flux::impl {
    template<int Scale>
    struct decimal_t {
        static_assert(Scale >= 0, "scale cannot be negative");

        ers::i64 units = 0;

        auto operator<=>(const decimal_t&) const = default;
    };


    FLUXMT_EXPORT Value to_decimal_value(ers::i64 units, int scale);
    FLUXMT_EXPORT ers::Result<ers::i64> to_decimal_units(const Value& value, int scale);
}


// Specializations -------------------------------------------------------------

template<int Scale>
struct flux::ext::value_traits<flux::impl::scaled_t<Scale>> {
    using type = impl::scaled_t<Scale>;


    static Value to_value(const type& what) {
        return Value(what.units);
    }

    static ers::Result<type> from_value(const Value& value) {
        return type {
            .units = ERS_TRY(impl::to_scaled_units(value))
        };
    }
};


template<int Scale>
struct flux::ext::value_traits<flux::impl::decimal_t<Scale>> {
    using type = impl::decimal_t<Scale>;


    static Value to_value(const type& what) {
        return impl::to_decimal_value(what.units, Scale);
    }

    static ers::Result<type> from_value(const Value& value) {
        return type {
            .units = ERS_TRY(impl::to_decimal_units(value, Scale))
        };
    }
};


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::scaled_t;
    using impl::decimal_t;
}
