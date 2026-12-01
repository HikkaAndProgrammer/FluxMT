#pragma once

// std
#include <string>
#include <string_view>

// fluxmt
#include <fluxmt/core/read/failure.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>

// export
#include <fluxmt/export.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    FLUXMT_EXPORT decoded_t<std::string> decode_string(const Value& value);
}


// Specializations -------------------------------------------------------------

template<>
struct flux::ext::value_traits<std::string> : value_codec<std::string, value_traits<std::string>> {
    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(const std::string& what, OnError&&) {
        return Value(what);
    }

    template<typename OnError>
    static impl::failure_result_t<OnError> decode_with(const Value& value, OnError&& on_error) {
        return impl::resolve(impl::decode_string(value), on_error);
    }
};


template<flux::impl::IsStringLike T>
struct flux::ext::value_traits<T> : value_encoder<T, value_traits<T>> {
    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(const T& what, OnError&&) {
        return Value(std::string(std::string_view(what)));
    }
};
