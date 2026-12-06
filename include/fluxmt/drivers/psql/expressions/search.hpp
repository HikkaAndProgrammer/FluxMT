#pragma once

// std
#include <utility>

// ers
#include <erslib/core/type/fixed_string.hpp>

// fluxmt
#include <fluxmt/sql/expr/expr.hpp>
#include <fluxmt/sql/expr/named.hpp>


namespace flux::impl::psql {
    template<ers::fixed_string Name>
    struct search_fn {
        template<typename C, IsExprLike T>
        auto operator()(C&& config, T&& text) const {
            auto cfg = [&] {
                if constexpr (std::is_base_of_v<Expr, std::remove_cvref_t<C>>)
                    return std::remove_cvref_t<C>(std::forward<C>(config));
                else
                    return Expr(std::forward<C>(config)).cast("regconfig");
            }();

            return retype<(needs_of<decltype(cfg), T>() | need_function(Name.to_sv(), 2))>(
                make_fn(Name.to_sv(), { Expr(cfg), Expr(std::forward<T>(text)) }));
        }
    };


    inline constexpr search_fn<"to_tsvector"> to_tsvector {};
    inline constexpr search_fn<"plainto_tsquery"> plainto_tsquery {};
    inline constexpr search_fn<"phraseto_tsquery"> phraseto_tsquery {};
    inline constexpr search_fn<"websearch_to_tsquery"> websearch_to_tsquery {};

    inline constexpr binary_op_fn<"@@"> ts_match {};
    inline constexpr named_fn<"ts_rank"> ts_rank {};
}
