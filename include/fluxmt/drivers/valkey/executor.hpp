#pragma once

// std
#include <concepts>
#include <string>
#include <utility>
#include <vector>

// fluxmt
#include <fluxmt/core/traits.hpp>
#include <fluxmt/drivers/valkey/backend.hpp>
#include <fluxmt/drivers/valkey/reply.hpp>
#include <fluxmt/drivers/valkey/transaction.hpp>
#include <fluxmt/query/executor.hpp>
#include <fluxmt/query/statement.hpp>

// export
#include <fluxmt/export.hpp>


namespace flux::impl::valkey {
    FLUXMT_EXPORT std::vector<Value> to_argv(const statement_t& statement);
    FLUXMT_EXPORT reply_t execute(transaction_base& tx, const statement_t& statement);
}


template<std::derived_from<flux::impl::valkey::transaction_base> NativeTx>
struct flux::ext::executor_traits<NativeTx> {
    using backend = impl::valkey::backend;
    using result = impl::valkey::reply_t;

    static result exec(NativeTx& tx, const impl::statement_t& statement) {
        return impl::valkey::execute(tx, statement);
    }
};


namespace flux::impl::valkey {
    template<IsStatementSource Source>
    void queue(transaction& tx, const Source& source) {
        tx.queue(to_argv(build_statement<transaction>(source).or_throw()));
    }

    template<typename... Args>
    statement_t command(std::string name, Args&&... args) {
        statement_t out { .text = "$1" };
        out.params.reserve(sizeof...(Args) + 1);

        out.params.emplace_back(std::move(name));
        (out.params.push_back(encode(std::forward<Args>(args))), ...);

        for (size_t i = 2; i <= out.params.size(); ++i)
            out.text += " $" + std::to_string(i);

        return out;
    }
}
