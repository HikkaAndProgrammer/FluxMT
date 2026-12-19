#pragma once

// std
#include <concepts>
#include <utility>

// ers
#include <erslib/core/type/general.hpp>

// fluxmt
#include <fluxmt/query/clause.hpp>
#include <fluxmt/sql/clauses/tag.hpp>
#include <fluxmt/sql/expr/expr.hpp>
#include <fluxmt/sql/slots/order.hpp>

// export
#include <fluxmt/export.hpp>


namespace flux::impl {
    enum class EOrder : ers::u8 { Asc, Desc };


    FLUXMT_EXPORT Clause make_order_clause(column_expr_t what, EOrder order);

    FLUXMT_EXPORT Clause make_order_random_clause();
    FLUXMT_EXPORT Clause make_order_stable_random_clause(column_expr_t key, ers::i64 seed);
}


namespace flux::impl::clauses {
    template<typename T>
        requires std::constructible_from<column_expr_t, T>
    auto order_by(T&& what, EOrder order = EOrder::Asc) {
        return SqlClause<&slots::order, column_need<T>()>(make_order_clause(column_expr_t(std::forward<T>(what)), order));
    }

    inline auto order_by_random() {
        return SqlClause<&slots::order, need_function("random", 0)>(make_order_random_clause());
    }

    template<typename K>
        requires std::constructible_from<column_expr_t, K>
    auto order_by_stable_random(K&& key, ers::i64 seed) {
        return SqlClause<&slots::order, (column_need<K>() | need_function("stable_hash", 1) | need_syntax(ESyntax::Cast))>(
            make_order_stable_random_clause(column_expr_t(std::forward<K>(key)), seed));
    }
}
