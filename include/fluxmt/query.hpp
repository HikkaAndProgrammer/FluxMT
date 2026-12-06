#pragma once

// Includes --------------------------------------------------------------------

#include <fluxmt/core/backend.hpp>
#include <fluxmt/core/connectable.hpp>
#include <fluxmt/core/error_code.hpp>
#include <fluxmt/core/info.hpp>
#include <fluxmt/core/numeric.hpp>
#include <fluxmt/core/pool.hpp>
#include <fluxmt/core/result_traits.hpp>
#include <fluxmt/core/text.hpp>
#include <fluxmt/core/try_invoke.hpp>
#include <fluxmt/core/tx.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>
#include <fluxmt/read.hpp>
#include <fluxmt/traits.hpp>
#include <fluxmt/query/clause.hpp>
#include <fluxmt/query/conditional.hpp>
#include <fluxmt/query/context.hpp>
#include <fluxmt/query/dialect.hpp>
#include <fluxmt/query/error_code.hpp>
#include <fluxmt/query/executor.hpp>
#include <fluxmt/query/layout.hpp>
#include <fluxmt/query/query.hpp>
#include <fluxmt/query/slot.hpp>
#include <fluxmt/query/slot_clause.hpp>
#include <fluxmt/query/statement.hpp>
#include <fluxmt/query/store.hpp>


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::Query;
    using impl::statement_t;
}


namespace flux::query {
    using impl::Clause;
    using impl::EArity;
    using impl::Layout;
    using impl::SlotClause;
    
    using impl::clauses::when;
    using impl::make_clause;

    using impl::slot_info_t;
    using impl::slot_info_view;
    using impl::slot_ref;
    using impl::slot_t;

    using impl::IsExecutor;
    using impl::IsStatementSource;
}


// Extension points: traits and polymorphic bases, nothing else

namespace flux::ext {
    using impl::Context;
    using impl::Dialect;
    using impl::IClause;
}
