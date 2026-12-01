#pragma once

// ers
#include <erslib/core/type/time.hpp>

// fluxmt
#include <fluxmt/core/read/failure.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>

// export
#include <fluxmt/export.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    FLUXMT_EXPORT decoded_t<ers::timestamp_t> decode_timestamp(const Value& value);
}


// Specializations -------------------------------------------------------------

template<>
struct flux::ext::value_traits<ers::timestamp_t> : value_codec<ers::timestamp_t, value_traits<ers::timestamp_t>> {
    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(const ers::timestamp_t& what, OnError&&) {
        return Value(what);
    }

    template<typename OnError>
    static impl::failure_result_t<OnError> decode_with(const Value& value, OnError&& on_error) {
        return impl::resolve(impl::decode_timestamp(value), on_error);
    }
};
