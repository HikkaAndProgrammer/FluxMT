#pragma once

// std
#include <concepts>
#include <cstddef>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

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


    template<typename... Ts>
    struct type_list {};
}


// Implementation --------------------------------------------------------------

// Scalar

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


// List

namespace flux::impl::valkey {
    template<typename T, typename OnError>
    failure_result_t<OnError> read_list_with(const Value& reply, OnError&& on_error) {
        const auto* items = reply.get_if<value_array_t>();

        if (!items)
            return on_error(mismatch("array", reply));


        std::vector<T> out;
        out.reserve(items->size());

        for (size_t i = 0; i < items->size(); ++i) {
            auto item = read_scalar_with<T>((*items)[i], none_on_failure<T> {});

            if (!item) {
                return on_error([&] {
                    return read_scalar_with<T>((*items)[i], result_on_failure<T> {}).extract_error()
                        .wrap(std::format("element {}", i));
                });
            }

            out.push_back(std::move(*item));
        }

        return out;
    }
}


// Tuple

namespace flux::impl::valkey {
    template<typename... Ts, size_t... I, typename OnError>
    failure_result_t<OnError> read_tuple_items(
        const value_array_t& items, type_list<Ts...>, std::index_sequence<I...>, OnError&& on_error) {
        std::tuple<ers::maybe<Ts>...> parts {
            read_scalar_with<Ts>(items[I], none_on_failure<Ts> {})...
        };

        size_t failed = items.size();
        ((!std::get<I>(parts) && failed == items.size() ? void(failed = I) : void()), ...);

        if (failed != items.size()) {
            return on_error([&]() -> ers::Diagnostic {
                std::optional<ers::Diagnostic> error;

                ((failed == I
                    ? void(error.emplace(read_scalar_with<Ts>(items[I], result_on_failure<Ts> {}).extract_error()
                        .wrap(std::format("element {}", I))))
                    : void()), ...);

                return std::move(*error);
            });
        }

        return std::tuple<Ts...>(std::move(*std::get<I>(parts))...);
    }

    template<typename... Ts, typename OnError>
    failure_result_t<OnError> read_tuple_with(const Value& reply, OnError&& on_error) {
        const auto* items = reply.get_if<value_array_t>();

        if (!items)
            return on_error(mismatch("array", reply));

        if (items->size() != sizeof...(Ts)) {
            return on_error([&] {
                return ers::make_error(EReadError::ShapeMismatch, "wanted {} elements, got {}",
                    sizeof...(Ts), items->size());
            });
        }

        return read_tuple_items(*items, type_list<Ts...> {}, std::index_sequence_for<Ts...> {}, on_error);
    }
}


// Hash

namespace flux::impl::valkey {
    template<typename V, typename OnError>
    failure_result_t<OnError> read_hash_with(const Value& reply, OnError&& on_error) {
        const auto* items = reply.get_if<value_array_t>();

        if (!items)
            return on_error(mismatch("array", reply));

        if (items->size() % 2 != 0) {
            return on_error([&] {
                return ers::make_error(EReadError::ShapeMismatch, "wanted key and value pairs, got {} elements",
                    items->size());
            });
        }


        std::map<std::string, V> out;

        for (size_t i = 0; i < items->size(); i += 2) {
            auto key = read_scalar_with<std::string>((*items)[i], none_on_failure<std::string> {});

            if (!key) {
                return on_error([&] {
                    return read_scalar_with<std::string>((*items)[i], result_on_failure<std::string> {})
                        .extract_error()
                        .wrap(std::format("key {}", i / 2));
                });
            }

            auto value = read_scalar_with<V>((*items)[i + 1], none_on_failure<V> {});

            if (!value) {
                return on_error([&] {
                    return read_scalar_with<V>((*items)[i + 1], result_on_failure<V> {})
                        .extract_error()
                        .wrap(std::format("field '{}'", *key));
                });
            }

            out.insert_or_assign(std::move(*key), std::move(*value));
        }

        return out;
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


    template<typename T>
    std::vector<T> read_list(const Value& reply) {
        return read_list_with<T>(reply, throw_on_failure<std::vector<T>> {});
    }

    template<typename T>
    ers::Result<std::vector<T>> try_read_list(const Value& reply) {
        return read_list_with<T>(reply, result_on_failure<std::vector<T>> {});
    }

    template<typename T>
    ers::maybe<std::vector<T>> maybe_read_list(const Value& reply) {
        return read_list_with<T>(reply, none_on_failure<std::vector<T>> {});
    }


    template<typename... Ts>
    std::tuple<Ts...> read_tuple(const Value& reply) {
        return read_tuple_with<Ts...>(reply, throw_on_failure<std::tuple<Ts...>> {});
    }

    template<typename... Ts>
    ers::Result<std::tuple<Ts...>> try_read_tuple(const Value& reply) {
        return read_tuple_with<Ts...>(reply, result_on_failure<std::tuple<Ts...>> {});
    }

    template<typename... Ts>
    ers::maybe<std::tuple<Ts...>> maybe_read_tuple(const Value& reply) {
        return read_tuple_with<Ts...>(reply, none_on_failure<std::tuple<Ts...>> {});
    }


    template<typename V>
    std::map<std::string, V> read_hash(const Value& reply) {
        return read_hash_with<V>(reply, throw_on_failure<std::map<std::string, V>> {});
    }

    template<typename V>
    ers::Result<std::map<std::string, V>> try_read_hash(const Value& reply) {
        return read_hash_with<V>(reply, result_on_failure<std::map<std::string, V>> {});
    }

    template<typename V>
    ers::maybe<std::map<std::string, V>> maybe_read_hash(const Value& reply) {
        return read_hash_with<V>(reply, none_on_failure<std::map<std::string, V>> {});
    }
}
