#pragma once

// std
#include <cmath>
#include <concepts>
#include <limits>

// ers
#include <erslib/core/type/general.hpp>

// fluxmt
#include <fluxmt/core/read/failure.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>

// export
#include <fluxmt/export.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    FLUXMT_EXPORT decoded_t<ers::f64> decode_f64(const Value& value);
}


// Specializations -------------------------------------------------------------

template<std::floating_point T>
struct flux::ext::value_traits<T> : value_codec<T, value_traits<T>> {
    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(T what, OnError&&) {
        return Value(static_cast<ers::f64>(what));
    }

    template<typename OnError>
    static impl::failure_result_t<OnError> decode_with(const Value& value, OnError&& on_error) {
        auto number = impl::decode_f64(value);

        if (!number)
            return on_error(number.error());

        if constexpr (sizeof(T) < sizeof(ers::f64)) {
            if (std::isfinite(*number) && std::abs(*number) > std::numeric_limits<T>::max())
                return on_error(impl::out_of_range("float", value));
        }

        return static_cast<T>(*number);
    }
};
