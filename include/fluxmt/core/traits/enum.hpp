#pragma once

// std
#include <type_traits>
#include <utility>

// ers
#include <erslib/core/type/general.hpp>

// fluxmt
#include <fluxmt/core/traits/integer.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>


// Specializations -------------------------------------------------------------

template<typename T>
    requires std::is_enum_v<T>
struct flux::ext::value_traits<T> : value_codec<T, value_traits<T>> {
    using underlying_type = std::underlying_type_t<T>;


    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(T what, OnError&&) {
        return Value(static_cast<ers::i64>(std::to_underlying(what)));
    }

    template<typename OnError>
    static impl::failure_result_t<OnError> decode_with(const Value& value, OnError&& on_error) {
        if (auto number = value_traits<underlying_type>::maybe_decode(value))
            return static_cast<T>(*number);

        return on_error([&] {
            return value_traits<underlying_type>::try_decode(value).extract_error();
        });
    }
};
