#pragma once

// std
#include <string>
#include <utility>

// ers
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/sql/context.hpp>
#include <fluxmt/sql/dialect.hpp>
#include <fluxmt/sql/error_code.hpp>
#include <fluxmt/sql/expr/expr.hpp>
#include <fluxmt/sql/expr/node.hpp>


namespace flux::impl::nodes {
    class EmptyArrayNode final : public IExprNode {
    public:
        // Member functions

        EmptyArrayNode(Expr array, std::string type) :
            _array(std::move(array)),
            _type(std::move(type)) {
        }


        // Observers

        EPrecedence precedence() const noexcept override { return EPrecedence::Comparison; }


        // Executors

        ers::Status render(SqlContext& ctx) const override {
            const auto empty_array = ctx.dialect().syntax().empty_array;

            if (!empty_array) {
                return ers::make_error(EQueryError::Unsupported, "an empty array test in '{}'",
                    ctx.dialect().name());
            }

            return empty_array(ctx, _array, _type);
        }


    private:
        Expr _array;
        std::string _type;
    };
}
