#pragma once

// std
#include <concepts>
#include <utility>

// ers
#include <erslib/core/type/general.hpp>

// fluxmt
#include <fluxmt/core/read/failure.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>

// export
#include <fluxmt/export.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    template<typename T>
    concept IsPlainInteger = std::integral<T>
        && !std::same_as<T, bool>
        && !std::same_as<T, char>
        && !std::same_as<T, wchar_t>
        && !std::same_as<T, char8_t>
        && !std::same_as<T, char16_t>
        && !std::same_as<T, char32_t>;


    FLUXMT_EXPORT decoded_t<ers::i64> decode_signed(const Value& value);
    FLUXMT_EXPORT decoded_t<ers::u64> decode_unsigned(const Value& value);
}


// Specializations -------------------------------------------------------------

template<flux::impl::IsPlainInteger T>
struct flux::ext::value_traits<T> : value_codec<T, value_traits<T>> {
    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(T what, OnError&&) {
        if constexpr (std::signed_integral<T>)
            return Value(static_cast<ers::i64>(what));
        else
            return Value(static_cast<ers::u64>(what));
    }

    template<typename OnError>
    static impl::failure_result_t<OnError> decode_with(const Value& value, OnError&& on_error) {
        auto number = [&] {
            if constexpr (std::signed_integral<T>)
                return impl::decode_signed(value);
            else
                return impl::decode_unsigned(value);
        }();

        if (!number)
            return on_error(number.error());

        if (!std::in_range<T>(*number))
            return on_error(impl::out_of_range("integer", value));

        return static_cast<T>(*number);
    }
};
