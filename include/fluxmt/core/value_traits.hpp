#pragma once

// std
#include <concepts>
#include <ranges>
#include <string_view>
#include <type_traits>
#include <utility>

// ers
#include <erslib/core/exception.hpp>
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/read/failure.hpp>
#include <fluxmt/core/value.hpp>


// Extension points ------------------------------------------------------------

namespace flux::ext {
    template<typename T>
    struct value_traits {};
}


// Details ---------------------------------------------------------------------

namespace flux::impl {
    template<typename T>
    concept IsFailure = std::invocable<const T&>
        && std::same_as<std::invoke_result_t<const T&>, ers::Diagnostic>;

    template<typename OnError>
    using failure_result_t = std::invoke_result_t<OnError, read_failure_t>;

    template<typename R>
    struct failure_probe_t {
        template<IsFailure F>
        R operator()(F&&) const;
    };


    template<typename T, typename OnError>
    failure_result_t<OnError> resolve(decoded_t<T>&& decoded, OnError&& on_error) {
        if (decoded)
            return std::move(*decoded);

        return on_error(decoded.error());
    }
}


namespace flux::impl {
    template<typename Self, typename T>
    concept HasEncodeCore = requires(const T& what) {
        { Self::encode_with(what, failure_probe_t<ers::maybe<Value>> {}) } -> std::same_as<ers::maybe<Value>>;
    };

    template<typename T>
    concept HasEncoder = requires(const T& what) {
        { ext::value_traits<T>::encode(what) } -> std::same_as<Value>;
        { ext::value_traits<T>::try_encode(what) } -> std::same_as<ers::Result<Value>>;
        { ext::value_traits<T>::maybe_encode(what) } -> std::same_as<ers::maybe<Value>>;
    };


    template<typename Self, typename T>
    concept HasDecodeCore = requires(const Value& value) {
        { Self::decode_with(value, failure_probe_t<ers::maybe<T>> {}) } -> std::same_as<ers::maybe<T>>;
    };

    template<typename T>
    concept HasDecoder = requires(const Value& value) {
        { ext::value_traits<T>::decode(value) } -> std::same_as<T>;
        { ext::value_traits<T>::try_decode(value) } -> std::same_as<ers::Result<T>>;
        { ext::value_traits<T>::maybe_decode(value) } -> std::same_as<ers::maybe<T>>;
    };
}


namespace flux::impl {
    template<typename T>
    concept IsValueConvertible = HasEncoder<std::remove_cvref_t<T>>
        && HasDecoder<std::remove_cvref_t<T>>;


    template<typename T>
    concept IsStringLike = std::convertible_to<const T&, std::string_view>;

    template<typename T>
    concept IsOptionalLike = !std::is_pointer_v<T> && !IsStringLike<T> && requires(const T& what) {
        static_cast<bool>(what);
        *what;
    };

    template<typename T>
    concept IsValueRange = std::ranges::input_range<const T>
        && !IsStringLike<T>
        && !IsOptionalLike<T>
        && HasEncoder<std::remove_cvref_t<std::ranges::range_reference_t<const T>>>;
}


// Implementation --------------------------------------------------------------

namespace flux::impl {
    template<typename T>
    struct throw_on_failure {
        T operator()(IsFailure auto&& failure) const {
            throw ers::make_conversion_error(failure().to_string());
        }
    };

    template<typename T>
    struct result_on_failure {
        ers::Result<T> operator()(IsFailure auto&& failure) const {
            return failure();
        }
    };

    template<typename T>
    struct none_on_failure {
        ers::maybe<T> operator()(IsFailure auto&&) const {
            return ers::none;
        }
    };
}


namespace flux::ext {
    template<typename T, typename Self>
    struct value_encoder {
        static Value encode(const T& what) requires impl::HasEncodeCore<Self, T> {
            return Self::encode_with(what, impl::throw_on_failure<Value> {});
        }

        static ers::Result<Value> try_encode(const T& what) requires impl::HasEncodeCore<Self, T> {
            return Self::encode_with(what, impl::result_on_failure<Value> {});
        }

        static ers::maybe<Value> maybe_encode(const T& what) requires impl::HasEncodeCore<Self, T> {
            return Self::encode_with(what, impl::none_on_failure<Value> {});
        }
    };


    template<typename T, typename Self>
    struct value_decoder {
        static T decode(const Value& value) requires impl::HasDecodeCore<Self, T> {
            return Self::decode_with(value, impl::throw_on_failure<T> {});
        }

        static ers::Result<T> try_decode(const Value& value) requires impl::HasDecodeCore<Self, T> {
            return Self::decode_with(value, impl::result_on_failure<T> {});
        }

        static ers::maybe<T> maybe_decode(const Value& value) requires impl::HasDecodeCore<Self, T> {
            return Self::decode_with(value, impl::none_on_failure<T> {});
        }
    };


    template<typename T, typename Self>
    struct value_codec : value_encoder<T, Self>, value_decoder<T, Self> {};
}


namespace flux::impl {
    template<HasEncoder T>
    Value encode(const T& what) {
        return ext::value_traits<T>::encode(what);
    }

    template<HasEncoder T>
    ers::Result<Value> try_encode(const T& what) {
        return ext::value_traits<T>::try_encode(what);
    }

    template<HasEncoder T>
    ers::maybe<Value> maybe_encode(const T& what) {
        return ext::value_traits<T>::maybe_encode(what);
    }


    template<HasDecoder T>
    T decode(const Value& value) {
        return ext::value_traits<T>::decode(value);
    }

    template<HasDecoder T>
    ers::Result<T> try_decode(const Value& value) {
        return ext::value_traits<T>::try_decode(value);
    }

    template<HasDecoder T>
    ers::maybe<T> maybe_decode(const Value& value) {
        return ext::value_traits<T>::maybe_decode(value);
    }
}


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::encode;
    using impl::try_encode;
    using impl::maybe_encode;

    using impl::decode;
    using impl::try_decode;
    using impl::maybe_decode;
}
