#pragma once

// std
#include <concepts>
#include <string>
#include <type_traits>
#include <utility>

// ers
#include <erslib/core/type/diagnostic.hpp>
#include <erslib/core/type/general.hpp>
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/read/failure.hpp>
#include <fluxmt/core/traits.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>

// export
#include <fluxmt/export.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl::valkey {
    enum class EReplyText : ers::u8 {
        Integer,
        Float,
        Bool,
        Bytes,
    };


    FLUXMT_EXPORT decoded_t<Value> parse_reply_text(EReplyText kind, const Value& reply);


    template<typename T>
    struct reply_text_kind {
        static constexpr bool present = false;
    };

    template<IsPlainInteger T>
    struct reply_text_kind<T> {
        static constexpr bool present = true;
        static constexpr EReplyText value = EReplyText::Integer;
    };

    template<std::floating_point T>
    struct reply_text_kind<T> {
        static constexpr bool present = true;
        static constexpr EReplyText value = EReplyText::Float;
    };

    template<>
    struct reply_text_kind<bool> {
        static constexpr bool present = true;
        static constexpr EReplyText value = EReplyText::Bool;
    };

    template<>
    struct reply_text_kind<value_bytes_t> {
        static constexpr bool present = true;
        static constexpr EReplyText value = EReplyText::Bytes;
    };


    template<typename T>
    struct is_maybe : std::false_type {};

    template<typename T>
    struct is_maybe<ers::maybe<T>> : std::true_type {
        using value_type = T;
    };
}


// Implementation --------------------------------------------------------------

namespace flux::impl::valkey {
    template<typename T, typename OnError>
    failure_result_t<OnError> read_scalar_with(const Value& reply, OnError&& on_error) {
        if constexpr (reply_text_kind<T>::present) {
            if (reply.get_if<std::string>()) {
                auto cell = parse_reply_text(reply_text_kind<T>::value, reply);

                if (!cell)
                    return on_error(cell.error());

                return ext::value_traits<T>::decode_with(*cell, on_error);
            }

            return ext::value_traits<T>::decode_with(reply, on_error);
        } else if constexpr (is_maybe<T>::value) {
            using inner_type = typename is_maybe<T>::value_type;

            if (reply.is_null())
                return T {};

            if (auto inner = read_scalar_with<inner_type>(reply, none_on_failure<inner_type> {}))
                return T(std::move(*inner));

            return on_error([&] {
                return read_scalar_with<inner_type>(reply, result_on_failure<inner_type> {}).extract_error();
            });
        } else if constexpr (std::is_enum_v<T>) {
            using inner_type = std::underlying_type_t<T>;

            if (auto inner = read_scalar_with<inner_type>(reply, none_on_failure<inner_type> {}))
                return static_cast<T>(*inner);

            return on_error([&] {
                return read_scalar_with<inner_type>(reply, result_on_failure<inner_type> {}).extract_error();
            });
        } else {
            static_assert(HasDecodeCore<ext::value_traits<T>, T>,
                "a Valkey reader needs value_traits<T> built on value_decoder (decode_with)");

            return ext::value_traits<T>::decode_with(reply, on_error);
        }
    }
}


// Public forms

namespace flux::impl::valkey {
    template<typename T>
    T read_scalar(const Value& reply) {
        return read_scalar_with<T>(reply, throw_on_failure<T> {});
    }

    template<typename T>
    ers::Result<T> try_read_scalar(const Value& reply) {
        return read_scalar_with<T>(reply, result_on_failure<T> {});
    }

    template<typename T>
    ers::maybe<T> maybe_read_scalar(const Value& reply) {
        return read_scalar_with<T>(reply, none_on_failure<T> {});
    }
}
