#pragma once

// std
#include <type_traits>
#include <utility>

// ers
#include <erslib/contrib/json.hpp>
#include <erslib/core/meta.hpp>

// fluxmt
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>
#include <fluxmt/traits/json.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    struct jsonb_t {};
    inline constexpr jsonb_t jsonb {};

    template<typename T>
    concept IsJsonbColumn = std::is_class_v<T>
        && (ers::meta::has_attribute(^^T, ^^jsonb_t) || utl::JsonVariant<T>)
        && utl::JsonConvertible<T>;
}


// Specializations -------------------------------------------------------------

template<flux::impl::IsJsonbColumn T>
struct flux::ext::value_traits<T> : value_codec<T, value_traits<T>> {
    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(const T& what, OnError&& on_error) {
        auto json = utl::try_write(what);

        if (!json) {
            return on_error([&] {
                return std::move(json).extract_error();
            });
        }

        return value_traits<utl::Json>::encode(*json);
    }

    template<typename OnError>
    static impl::failure_result_t<OnError> decode_with(const Value& value, OnError&& on_error) {
        auto json = value_traits<utl::Json>::maybe_decode(value);

        if (!json) {
            return on_error([&] {
                return value_traits<utl::Json>::try_decode(value).extract_error();
            });
        }

        auto parsed = utl::try_read<T>(*json);

        if (!parsed) {
            return on_error([&] {
                return std::move(parsed).extract_error();
            });
        }

        return std::move(*parsed);
    }
};


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::jsonb;
}
