#pragma once

// ers
#include <erslib/core/type/uuid.hpp>

// fluxmt
#include <fluxmt/core/read/failure.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>

// export
#include <fluxmt/export.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    FLUXMT_EXPORT decoded_t<ers::uuid> decode_uuid(const Value& value);
}


// Specializations -------------------------------------------------------------

template<>
struct flux::ext::value_traits<ers::uuid> : value_codec<ers::uuid, value_traits<ers::uuid>> {
    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(const ers::uuid& what, OnError&&) {
        return Value(what);
    }

    template<typename OnError>
    static impl::failure_result_t<OnError> decode_with(const Value& value, OnError&& on_error) {
        return impl::resolve(impl::decode_uuid(value), on_error);
    }
};
