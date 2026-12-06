#pragma once

// std
#include <type_traits>
#include <utility>

// ers
#include <erslib/core/type/maybe.hpp>

// fluxmt
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>


// Specializations -------------------------------------------------------------

template<typename T>
struct flux::ext::value_traits<ers::maybe<T>> : value_codec<ers::maybe<T>, value_traits<ers::maybe<T>>> {
    template<typename OnError>
        requires impl::HasEncoder<T>
    static impl::failure_result_t<OnError> encode_with(const ers::maybe<T>& what, OnError&& on_error) {
        if (!what)
            return Value();

        if (auto inner = value_traits<T>::maybe_encode(*what))
            return std::move(*inner);

        return on_error([&] {
            return value_traits<T>::try_encode(*what).extract_error();
        });
    }

    template<typename OnError>
        requires impl::HasDecoder<T>
    static impl::failure_result_t<OnError> decode_with(const Value& value, OnError&& on_error) {
        if (value.is_null())
            return ers::maybe<T> {};

        if (auto inner = value_traits<T>::maybe_decode(value))
            return std::move(inner);

        return on_error([&] {
            return value_traits<T>::try_decode(value).extract_error();
        });
    }
};


template<typename T>
    requires flux::impl::IsOptionalLike<T>
        && flux::impl::HasEncoder<std::remove_cvref_t<decltype(*std::declval<const T&>())>>
struct flux::ext::value_traits<T> : value_encoder<T, value_traits<T>> {
    using inner_type = std::remove_cvref_t<decltype(*std::declval<const T&>())>;


    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(const T& what, OnError&& on_error) {
        if (!what)
            return Value();

        if (auto inner = value_traits<inner_type>::maybe_encode(*what))
            return std::move(*inner);

        return on_error([&] {
            return value_traits<inner_type>::try_encode(*what).extract_error();
        });
    }
};
