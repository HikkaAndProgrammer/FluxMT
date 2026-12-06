#pragma once

// std
#include <concepts>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <vector>

// ers
#include <erslib/core/type/fixed_string.hpp>

// fluxmt
#include <fluxmt/sql/expr/concepts.hpp>
#include <fluxmt/sql/expr/expr.hpp>
#include <fluxmt/sql/expr/factories.hpp>
#include <fluxmt/sql/expr/named.hpp>


// Implementation --------------------------------------------------------------

namespace flux::impl {
    template<typename K>
    auto json_key(K&& key) {
        using U = std::remove_cvref_t<K>;

        if constexpr (std::is_base_of_v<Expr, U>)
            return U(std::forward<K>(key));
        else if constexpr (IsStringLike<K>)
            return Expr(std::forward<K>(key)).cast("text");
        else
            return Expr(std::forward<K>(key)).cast("integer");
    }

    template<ers::fixed_string Op>
    struct json_access_fn {
        template<IsExprLike J, typename K>
            requires (std::is_base_of_v<Expr, std::remove_cvref_t<K>> || IsStringLike<K> || std::integral<std::remove_cvref_t<K>>)
        auto operator()(J&& json, K&& key) const {
            auto item = json_key(std::forward<K>(key));

            return retype<needs_of<J, decltype(item)>()>(
                make_binary(Op.to_sv(), Expr(std::forward<J>(json)), Expr(item), EPrecedence::Other));
        }
    };

    template<typename K>
    auto json_object_key(K&& key) {
        using U = std::remove_cvref_t<K>;

        if constexpr (std::is_base_of_v<Expr, U>)
            return U(std::forward<K>(key));
        else if constexpr (IsStringLike<K>)
            return Expr(std::forward<K>(key)).cast("text");
        else
            return Expr(std::forward<K>(key));
    }

    struct json_object_fn {
        template<typename... Args>
        auto operator()(Args&&... args) const {
            static_assert(sizeof...(Args) % 2 == 0, "json_object takes pairs of a key and a value.");

            std::vector<Expr> items;
            items.reserve(sizeof...(Args));

            size_t index = 0;

            ([&] {
                if (index++ % 2 == 0)
                    items.push_back(Expr(json_object_key(std::forward<Args>(args))));
                else
                    items.push_back(Expr(std::forward<Args>(args)));
            }(), ...);

            return retype<(needs_of<Args...>() | need_syntax(ESyntax::Cast) | need_function("json_object", sizeof...(Args)))>(
                make_fn("json_object", std::move(items)));
        }
    };
}


namespace flux::impl::clauses {
    inline constexpr json_access_fn<"->"> json_get {};
    inline constexpr json_access_fn<"->>"> json_text {};

    inline constexpr json_object_fn json_object {};
    inline constexpr named_fn<"json_array"> json_array {};
}
