#pragma once

// fluxmt
#include <fluxmt/core/read/failure.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>

// export
#include <fluxmt/export.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    FLUXMT_EXPORT decoded_t<custom_value_t> decode_custom(const Value& value);
}


// Specializations -------------------------------------------------------------

template<>
struct flux::ext::value_traits<flux::Value> : value_codec<Value, value_traits<Value>> {
    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(const Value& what, OnError&&) {
        return what;
    }

    template<typename OnError>
    static impl::failure_result_t<OnError> decode_with(const Value& value, OnError&&) {
        return value;
    }
};


template<>
struct flux::ext::value_traits<flux::custom_value_t> : value_codec<custom_value_t, value_traits<custom_value_t>> {
    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(const custom_value_t& what, OnError&&) {
        return Value(what);
    }

    template<typename OnError>
    static impl::failure_result_t<OnError> decode_with(const Value& value, OnError&& on_error) {
        return impl::resolve(impl::decode_custom(value), on_error);
    }
};
