#pragma once

// fluxmt
#include <fluxmt/core/read/failure.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>

// export
#include <fluxmt/export.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    FLUXMT_EXPORT decoded_t<value_bytes_t> decode_bytes(const Value& value);
}


// Specializations -------------------------------------------------------------

template<>
struct flux::ext::value_traits<flux::value_bytes_t> : value_codec<value_bytes_t, value_traits<value_bytes_t>> {
    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(const value_bytes_t& what, OnError&&) {
        return Value(what);
    }

    template<typename OnError>
    static impl::failure_result_t<OnError> decode_with(const Value& value, OnError&& on_error) {
        return impl::resolve(impl::decode_bytes(value), on_error);
    }
};
