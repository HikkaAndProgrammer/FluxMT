#pragma once

// std
#include <utility>

// ers
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/sql/context.hpp>
#include <fluxmt/sql/dialect.hpp>
#include <fluxmt/sql/expr/expr.hpp>
#include <fluxmt/sql/expr/node.hpp>
#include <fluxmt/sql/syntax.hpp>

// nodes
#include "../common.hpp"


namespace flux::impl::nodes {
    class LikeNode final : public IExprNode {
    public:
        // Member functions

        LikeNode(Expr lhs, Expr rhs) :
            _lhs(std::move(lhs)),
            _rhs(std::move(rhs)) {
        }


        // Observers

        EPrecedence precedence() const noexcept override { return EPrecedence::Like; }


        // Executors

        ers::Status render(SqlContext& ctx) const override {
            const auto like = ctx.dialect().syntax().like;
            return (like ? like : &syntax::like_operator)(ctx, _lhs, _rhs);
        }


    private:
        Expr _lhs;
        Expr _rhs;
    };
}
