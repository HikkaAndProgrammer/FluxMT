#pragma once

// std
#include <compare>

// ers
#include <erslib/core/type/general.hpp>

// fluxmt
#include <fluxmt/core/numeric.hpp>
#include <fluxmt/core/read/failure.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>

// export
#include <fluxmt/export.hpp>


// Implementation --------------------------------------------------------------

namespace flux::impl {
    template<int Scale>
    struct scaled_t {
        static_assert(Scale >= 0, "scale cannot be negative");

        ers::i64 units = 0;

        auto operator<=>(const scaled_t&) const = default;
    };


    template<int Scale>
    struct decimal_t {
        static_assert(Scale >= 0, "scale cannot be negative");

        ers::i64 units = 0;

        auto operator<=>(const decimal_t&) const = default;
    };


    FLUXMT_EXPORT decoded_t<ers::i64> decode_scaled_units(const Value& value);
    FLUXMT_EXPORT Value encode_decimal(ers::i64 units, int scale);
}


// Specializations -------------------------------------------------------------

template<int Scale>
struct flux::ext::value_traits<flux::impl::scaled_t<Scale>> : value_codec<impl::scaled_t<Scale>, value_traits<impl::scaled_t<Scale>>> {
    using type = impl::scaled_t<Scale>;


    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(const type& what, OnError&&) {
        return Value(what.units);
    }

    template<typename OnError>
    static impl::failure_result_t<OnError> decode_with(const Value& value, OnError&& on_error) {
        auto units = impl::decode_scaled_units(value);

        if (!units)
            return on_error(units.error());

        return type { .units = *units };
    }
};


template<int Scale>
struct flux::ext::value_traits<flux::impl::decimal_t<Scale>> : value_codec<impl::decimal_t<Scale>, value_traits<impl::decimal_t<Scale>>> {
    using type = impl::decimal_t<Scale>;


    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(const type& what, OnError&&) {
        return impl::encode_decimal(what.units, Scale);
    }

    template<typename OnError>
    static impl::failure_result_t<OnError> decode_with(const Value& value, OnError&& on_error) {
        auto number = impl::decode_numeric(value);

        if (!number)
            return on_error(impl::mismatch("decimal", value));

        if (auto units = impl::maybe_i64(*number, Scale))
            return type { .units = *units };

        return on_error([&number] {
            return impl::try_i64(*number, Scale).extract_error();
        });
    }
};


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::scaled_t;
    using impl::decimal_t;
}
