#pragma once

// fluxmt
#include <fluxmt/core/read/failure.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>

// export
#include <fluxmt/export.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    FLUXMT_EXPORT decoded_t<bool> decode_bool(const Value& value);
}


// Specializations -------------------------------------------------------------

template<>
struct flux::ext::value_traits<bool> : value_codec<bool, value_traits<bool>> {
    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(bool what, OnError&&) {
        return Value(what);
    }

    template<typename OnError>
    static impl::failure_result_t<OnError> decode_with(const Value& value, OnError&& on_error) {
        return impl::resolve(impl::decode_bool(value), on_error);
    }
};
