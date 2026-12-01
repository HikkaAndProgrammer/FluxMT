#pragma once

// std
#include <cstddef>
#include <format>
#include <ranges>
#include <type_traits>
#include <utility>
#include <vector>

// fluxmt
#include <fluxmt/core/read/failure.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    template<typename E, typename Range, typename OnError>
    failure_result_t<OnError> encode_items(const Range& what, OnError&& on_error) {
        value_array_t items;

        if constexpr (std::ranges::sized_range<const Range>)
            items.reserve(std::ranges::size(what));

        size_t i = 0;

        for (const auto& it : what) {
            auto item = ext::value_traits<E>::maybe_encode(it);

            if (!item) {
                return on_error([&] {
                    return ext::value_traits<E>::try_encode(it).extract_error()
                        .wrap(std::format("element {}", i));
                });
            }

            items.push_back(std::move(*item));
            ++i;
        }

        return Value(std::move(items));
    }
}


// Specializations -------------------------------------------------------------

template<typename T, typename Alloc>
struct flux::ext::value_traits<std::vector<T, Alloc>> : value_codec<std::vector<T, Alloc>, value_traits<std::vector<T, Alloc>>> {
    using type = std::vector<T, Alloc>;


    template<typename OnError>
        requires impl::HasEncoder<T>
    static impl::failure_result_t<OnError> encode_with(const type& what, OnError&& on_error) {
        return impl::encode_items<T>(what, on_error);
    }

    template<typename OnError>
        requires impl::HasDecoder<T>
    static impl::failure_result_t<OnError> decode_with(const Value& value, OnError&& on_error) {
        const auto* items = value.get_if<value_array_t>();

        if (!items)
            return on_error(impl::mismatch("array", value));


        type out;
        out.reserve(items->size());

        for (size_t i = 0; i < items->size(); ++i) {
            auto item = value_traits<T>::maybe_decode((*items)[i]);

            if (!item) {
                return on_error([&] {
                    return value_traits<T>::try_decode((*items)[i]).extract_error()
                        .wrap(std::format("element {}", i));
                });
            }

            out.push_back(std::move(*item));
        }

        return out;
    }
};


template<flux::impl::IsValueRange T>
struct flux::ext::value_traits<T> : value_encoder<T, value_traits<T>> {
    using element_type = std::remove_cvref_t<std::ranges::range_reference_t<const T>>;


    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(const T& what, OnError&& on_error) {
        return impl::encode_items<element_type>(what, on_error);
    }
};
